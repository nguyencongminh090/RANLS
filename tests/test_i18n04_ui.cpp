// I18N-04 — widget-level: the Ctrl+K palette rows show the title in the UI language,
// while the ids/order a query returns are the same in English and Vietnamese (L7).
// Links gtkmm; self-skips with no display server.

#include "vendor/doctest.h"

#include <gtkmm.h>

#include "i18n/i18n.h"
#include "ui/command_palette.h"
#include "ui/palette_catalog.h"

#include <chrono>
#include <fstream>
#include <sstream>

namespace {

bool gtkReady() { return gtk_init_check(); }

void pump(int ms = 50)
{
    auto *ctx = g_main_context_default();
    const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
    while (std::chrono::steady_clock::now() < end)
        while (g_main_context_iteration(ctx, FALSE)) {}
}

std::string slurp(const std::string &path)
{
    std::ifstream f(path, std::ios::binary);
    std::stringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

struct Fixture {
    Gtk::Window win;
    Gtk::Box    root{Gtk::Orientation::VERTICAL};
    std::unique_ptr<CommandPalette> palette;

    Fixture()
    {
        const std::string vi = slurp(I18N_VI_PATH);
        i18n::setCatalogLoader([vi](std::string_view code) { return code == "vi" ? vi : std::string(); });
        i18n::setLanguage("en");
        win.set_child(root);
        win.set_default_size(800, 600);
        win.present();
        pump();
        palette = std::make_unique<CommandPalette>(root, slurp(PALETTE_LEXICON_PATH));
        palette->setItemsProvider([]() {
            std::vector<CommandSpec> specs;
            for (const auto &c : palette_catalog::kCommands)
                specs.push_back({"x", std::string(c.name), "!" + std::string(c.name),
                                 "English summary of " + std::string(c.name)});
            std::vector<PaletteItem> items;
            for (auto &e : palette_catalog::buildEntries(specs)) {
                PaletteItem it;
                it.entry = std::move(e);
                items.push_back(std::move(it));
            }
            return items;
        });
    }
    ~Fixture()
    {
        palette.reset();
        i18n::setCatalogLoader(nullptr);
        i18n::setLanguage("en");
    }
    // Ids + primary titles shown for `query` under UI language `lang`.
    std::pair<std::vector<std::string>, std::vector<std::string>> run(const char *lang, const std::string &query)
    {
        i18n::setLanguage(lang);
        palette->open();
        palette->setQuery(query);
        return {palette->resultIds(), palette->resultTitles()};
    }
};

}  // namespace

TEST_CASE("I18N-04 palette rows: English titles under en, Vietnamese under vi (action, setting, command)")
{
    if (!gtkReady()) { MESSAGE("no display: skipped"); return; }
    Fixture f;

    auto [ids, titles] = f.run("en", "settings");
    REQUIRE_FALSE(ids.empty());
    CHECK(ids.front() == "act.settings");
    CHECK(titles.front() == "Settings");

    std::tie(ids, titles) = f.run("vi", "settings");  // English query, Vietnamese UI
    REQUIRE_FALSE(ids.empty());
    CHECK(ids.front() == "act.settings");
    CHECK(titles.front() == "Cài đặt");

    std::tie(ids, titles) = f.run("vi", "threads");
    REQUIRE_FALSE(ids.empty());
    CHECK(ids.front() == "set.threads");
    CHECK(titles.front() == "Số luồng");

    std::tie(ids, titles) = f.run("en", "threads");
    REQUIRE_FALSE(ids.empty());
    CHECK(titles.front() == "Threads");

    std::tie(ids, titles) = f.run("vi", "!undo");
    REQUIRE_FALSE(ids.empty());
    CHECK(ids.front() == "cmd.undo");
    CHECK(titles.front() == "!undo \xE2\x80\x94 Lùi một nước");

    std::tie(ids, titles) = f.run("en", "!undo");
    REQUIRE_FALSE(ids.empty());
    CHECK(titles.front() == "!undo \xE2\x80\x94 English summary of undo");
}

TEST_CASE("I18N-04 palette: the same query returns the same ids in the same order in en and vi (L7)")
{
    if (!gtkReady()) { MESSAGE("no display: skipped"); return; }
    Fixture f;
    for (const char *q : {"cài đặt", "settings", "cai dat", "ván mới", "new game", "luật", "rule", "phân tích",
                          "analyze", "số luồng", "threads", "!trợ giúp", "!help", "@ngôn ngữ", "@language",
                          ">thoát", ">quit"}) {
        const auto en = f.run("en", q).first;
        const auto vi = f.run("vi", q).first;
        CHECK_MESSAGE(en == vi, "query: " << q);
    }
    CHECK_FALSE(f.run("vi", "cài đặt").first.empty());
}

TEST_CASE("UIR-07 open palette refreshes titles and restores keyboard focus on close")
{
    if (!gtkReady()) { MESSAGE("no display: skipped"); return; }
    Fixture f;
    auto *opener = Gtk::make_managed<Gtk::Button>("Open");
    f.root.append(*opener);
    f.win.set_default_size(420, 320);
    pump();
    REQUIRE(opener->grab_focus());
    auto [ids, titles] = f.run("en", "settings");
    REQUIRE_FALSE(ids.empty());
    CHECK(titles.front() == "Settings");
    i18n::setLanguage("vi");
    f.palette->retranslate();
    REQUIRE(f.palette->resultIds() == ids);
    CHECK(f.palette->resultTitles().front() == "Cài đặt");
    f.palette->close();
    pump();
    CHECK(f.win.get_focus() == opener);
}

TEST_CASE("UIR-07 palette keeps the last keyboard selection visible on a short display")
{
    if (!gtkReady()) { MESSAGE("no display: skipped"); return; }
    Fixture f;
    f.win.set_default_size(420, 320);
    pump();
    const auto [ids, titles] = f.run("vi", "@");
    REQUIRE(ids.size() == 8);
    pump(150);

    // Inspect the actual viewport rather than relying on the selected index.
    auto findList = [](auto &&find, GtkWidget *widget) -> GtkListBox * {
        if (GTK_IS_LIST_BOX(widget)) return GTK_LIST_BOX(widget);
        for (auto *c = gtk_widget_get_first_child(widget); c; c = gtk_widget_get_next_sibling(c))
            if (auto *list = find(find, c)) return list;
        return nullptr;
    };
    auto *list = findList(findList, GTK_WIDGET(f.root.gobj()));
    REQUIRE(list != nullptr);
    auto *scroller = gtk_widget_get_ancestor(GTK_WIDGET(list), GTK_TYPE_SCROLLED_WINDOW);
    REQUIRE(scroller != nullptr);
    auto *adjustment = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(scroller));
    REQUIRE(gtk_adjustment_get_upper(adjustment) > gtk_adjustment_get_page_size(adjustment));
    for (int i = 0; i < 7; ++i)
        f.palette->moveSelection(1);
    pump();
    auto *selected = gtk_list_box_get_selected_row(list);
    REQUIRE(selected != nullptr);
    CHECK(gtk_list_box_row_get_index(selected) == 7);
    graphene_rect_t bounds{};
    REQUIRE(gtk_widget_compute_bounds(GTK_WIDGET(selected), GTK_WIDGET(list), &bounds));
    const double bottom = gtk_adjustment_get_value(adjustment) + gtk_adjustment_get_page_size(adjustment);
    CHECK(bounds.origin.y + bounds.size.height <= bottom + 1);
    f.palette->setQuery("@ ");
    pump();
    REQUIRE(f.palette->resultIds().size() == 8);
    REQUIRE(gtk_list_box_get_selected_row(list) != nullptr);
    CHECK(gtk_list_box_row_get_index(gtk_list_box_get_selected_row(list)) == 0);
    CHECK(gtk_adjustment_get_value(adjustment) == doctest::Approx(0.0));
    f.palette->moveSelection(7);
    pump();
    CHECK(gtk_adjustment_get_value(adjustment) > 0);
    f.palette->moveSelection(-7);
    pump();
    CHECK(gtk_adjustment_get_value(adjustment) == doctest::Approx(0.0));
    f.palette->close();
}
