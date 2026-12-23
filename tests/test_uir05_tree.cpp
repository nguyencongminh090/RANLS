#include "vendor/doctest.h"
#include "ui/analysis_panel.h"
#include "i18n/i18n.h"

#include <fstream>

namespace {
void settle()
{
    const auto until = g_get_monotonic_time() + 160000;
    while (g_get_monotonic_time() < until) {
        g_main_context_iteration(nullptr, FALSE);
        g_usleep(1000);
    }
}
}

struct RanlsUir05Probe {
    GameState game{15};
    AnalysisPanel panel{game};
    Gtk::Window window;
    TreeNodeView &visual = panel.treeNodeView();
    TreeExplorer &table = panel.tree();
    int picks = 0;

    RanlsUir05Probe()
    {
        window.set_default_size(500, 520);
        window.set_child(panel);
        panel.setReducedMotion(true);
        panel.split().set_position(310);
        window.present();
        settle();
        table.signal_node_selected.connect([this](auto) { ++picks; });
        visual.signal_node_clicked.connect([this](auto) { ++picks; });
    }

    void checkPath()
    {
        const auto path = game.currentPath();
        REQUIRE(visual.selected_ >= 0);
        CHECK(visual.nodes_[visual.selected_].path == path);
        CHECK(table.store_->get_n_items() == path.size());
        REQUIRE(table.selection_->get_selected() == path.size() - 1);
        auto row = table.store_->get_item(table.selection_->get_selected());
        CHECK(row->path == path);
        CHECK(row->isCurrent);
        CHECK(panel.winGraph().currentIndex_ == game.history().currentIndex());
    }

    void collapse()
    {
        CHECK(panel.visualTabLabel_.get_text() == "Tree");
        CHECK(panel.tableTabLabel_.get_text() == "Line");
        auto checkIcon = [](Gtk::Label &label, const char *name) {
            auto *icon = dynamic_cast<Gtk::Image *>(label.get_prev_sibling());
            REQUIRE(icon);
            CHECK(icon->get_icon_name() == name);
            CHECK(icon->get_pixel_size() == 16);
        };
        checkIcon(panel.visualTabLabel_, "ranls-tree-symbolic");
        checkIcon(panel.tableTabLabel_, "ranls-line-symbolic");
        auto click = [](Gtk::Button &button) { g_signal_emit_by_name(button.gobj(), "clicked"); };
        click(panel.tableTab_);
        settle();
        REQUIRE(table.get_mapped());
        const int height = panel.upperBox_.get_height();
        REQUIRE(panel.toggleTree_.grab_focus());
        click(panel.toggleTree_);
        settle();
        CHECK(panel.treeCollapsed());
        CHECK_FALSE(table.get_mapped());
        CHECK(panel.upperBox_.get_height() > height);
        CHECK(panel.toggleTree_.has_focus());
        CHECK_FALSE(panel.tableTab_.get_active());
        REQUIRE(game.makeMove({7,7}));
        click(panel.toggleTree_);
        settle();
        CHECK(table.get_mapped());
        CHECK(panel.tableTab_.get_active());
        CHECK(panel.toggleTree_.has_focus());
        checkPath();

        click(panel.tableTab_);
        REQUIRE(panel.treeCollapsed());
        panel.setLayout(true, false);
        panel.pages_.set_visible_child("tree");
        settle();
        CHECK_FALSE(panel.toggleTree_.get_visible());
        CHECK(table.get_mapped());
        panel.setLayout(false, false);
        settle();
        CHECK_FALSE(table.get_mapped());
        click(panel.visualTab_);
        settle();
        CHECK(visual.get_mapped());
        CHECK_FALSE(panel.treeCollapsed());
        CHECK(picks == 0);
    }

    void story()
    {
        for (auto move : std::vector<Coord>{{7,7},{8,6},{8,8},{6,6},{7,6},{9,7}})
            REQUIRE(game.makeMove(move));
        for (int i = 0; i < 3; ++i) REQUIRE(game.undoMove());
        REQUIRE(game.makeMove({6,8}));
        REQUIRE(game.makeMove({7,9}));
        settle();
        checkPath();
        CHECK(visual.nodes_[visual.selected_].label == "5. H6   Selected");
        CHECK(table.store_->get_item(2)->line == "Fork (2 lines)");
        CHECK(table.store_->get_item(3)->line == "Alternate to 4. G9");
        panel.treePages_.set_visible_child("table");
        settle();
        checkPath();
        panel.treePages_.set_visible_child("visual");
        settle();
        checkPath();
        CHECK(picks == 0);
        // UI-30: nodes are unlabelled, so columns stay one node wide.
        CHECK(visual.cellW_ == 32);
        for (int i = 0; i < int(visual.nodes_.size()); ++i) {
            const auto &n = visual.nodes_[i];
            CHECK(visual.hit(16 + n.col * 32, 16 + n.row * 32) == i);
        }
        REQUIRE(visual.drawArea_.grab_focus());
        CHECK_FALSE(visual.navigate(GDK_KEY_Up, 0, Gdk::ModifierType::CONTROL_MASK));
        REQUIRE(visual.navigate(GDK_KEY_Up, 0, {}));
        REQUIRE(visual.navigate(GDK_KEY_Down, 0, {}));
        CHECK(visual.cursor_ == visual.selected_);
        REQUIRE(visual.navigate(GDK_KEY_Up, 0, {}));
        REQUIRE(visual.navigate(GDK_KEY_Left, 0, {}));
        CHECK(visual.nodes_[visual.cursor_].label == "4. G9");
        REQUIRE(visual.navigate(GDK_KEY_Right, 0, {}));
        CHECK(visual.nodes_[visual.cursor_].label == "4. G7");
        REQUIRE(visual.navigate(GDK_KEY_Left, 0, {}));
        CHECK(picks == 0);
        REQUIRE(visual.navigate(GDK_KEY_Return, 0, {}));
        CHECK(picks == 1);
        checkPath();
        CHECK(table.store_->get_item(3)->moveStr == "G9");
        panel.treePages_.set_visible_child("table");
        settle();
        table.selection_->set_selected(2);
        CHECK(picks == 2);
        checkPath();
        CHECK(game.history().moveCount() == 3);
        game.setAnalyzing(true);
        table.selection_->set_selected(0);
        CHECK(picks == 3);
        checkPath();
        CHECK(game.history().moveCount() == 3);
    }

    void loadedColours()
    {
        // Loaded positions choose their own colours, so ply parity is not enough.
        REQUIRE(game.loadPosition({{{7,7}, Stone::White}, {{8,6}, Stone::White}, {{6,8}, Stone::Black}}));
        settle();
        REQUIRE(table.store_->get_n_items() == 3);
        CHECK(table.store_->get_item(0)->stone == Stone::White);
        CHECK(table.store_->get_item(1)->stone == Stone::White);
        CHECK(table.store_->get_item(2)->stone == Stone::Black);
        // Same squares, swapped colours: the rows must not stay stale.
        REQUIRE(game.loadPosition({{{7,7}, Stone::Black}, {{8,6}, Stone::White}, {{6,8}, Stone::Black}}));
        settle();
        CHECK(table.store_->get_item(0)->stone == Stone::Black);
    }

    void translate()
    {
        REQUIRE(game.makeMove({7,7}));
        REQUIRE(game.makeMove({8,6}));
        REQUIRE(game.undoMove());
        REQUIRE(game.makeMove({6,8}));
        panel.setLayout(true, false);
        panel.pages_.set_visible_child("tree");
        panel.retranslate();
        settle();
        CHECK(visual.get_mapped());
        CHECK(panel.treePages_.get_page(visual)->get_title() == "Sơ đồ (mọi nhánh)");
        CHECK(panel.treePages_.get_page(table)->get_title() == "Bảng (nhánh hiện tại)");
        CHECK(panel.visualTabLabel_.get_text() == "Cây");
        CHECK(panel.tableTabLabel_.get_text() == "Nhánh");
        CHECK(panel.visualTab_.get_tooltip_text().raw().find("mọi nhánh") != std::string::npos);
        CHECK(panel.tableTab_.get_tooltip_text().raw().find("nhánh hiện tại") != std::string::npos);
        CHECK(visual.nodes_[visual.selected_].label == "2. G7   Đã chọn");
        panel.treePages_.set_visible_child("table");
        settle();
        CHECK(table.get_mapped());
        CHECK(table.columns_.back()->get_expand());
        CHECK(table.columns_.back()->get_title() == "Nhánh");
        CHECK(table.store_->get_item(0)->line == "Rẽ nhánh (2 nhánh)");
        CHECK(table.store_->get_item(1)->line == "Thay cho 2. I9");
        CHECK(panel.treePages_.get_transition_type() == Gtk::StackTransitionType::NONE);
        CHECK(picks == 0);
        checkPath();
    }

    void deep()
    {
        for (int i = 0; i < 96; ++i) REQUIRE(game.makeMove({i%15, i/15}));
        for (int i = 0; i < 25; ++i) {
            REQUIRE(game.undoMove());
            REQUIRE(game.makeMove({i%15, 11 + i/15}));
        }
        settle();
        checkPath();
        auto h = visual.get_hadjustment();
        auto v = visual.get_vadjustment();
        CHECK(h->get_value() > 0);
        CHECK(v->get_value() + v->get_page_size() >= v->get_upper() - 1);
        REQUIRE(visual.drawArea_.grab_focus());
        REQUIRE(visual.navigate(GDK_KEY_Left, 0, {}));
        const int cursor = visual.cursor_;
        v->set_value(0);
        h->set_value(0);
        PVLine pv;
        pv.score = .6;
        game.setAnalysisData({pv}, {});
        game.flush();
        settle();
        CHECK(v->get_value() == 0);
        CHECK(h->get_value() == 0);
        CHECK(visual.cursor_ == cursor);
        panel.treePages_.set_visible_child("table");
        settle();
        checkPath();
        auto a = table.get_vadjustment();
        REQUIRE(a->get_upper() > a->get_page_size());
        CHECK(a->get_value() + a->get_page_size() >= a->get_upper() - 1);
        a->set_value(0);
        pv.depth = 20;
        game.setAnalysisData({pv}, {});
        game.flush();
        settle();
        CHECK(a->get_value() == 0);
        REQUIRE(game.undoMove());
        settle();
        CHECK(a->get_value() + a->get_page_size() >= a->get_upper() - 1);
        CHECK(picks == 0);
        checkPath();
    }
};

TEST_CASE("UIR-05: folding the tree frees space and preserves selection")
{
    if (!gtk_init_check()) return;
    RanlsUir05Probe{}.collapse();
}

TEST_CASE("UIR-05: branch switch, keyboard activation, graph and selection guard")
{
    if (!gtk_init_check()) return;
    RanlsUir05Probe{}.story();
}

TEST_CASE("UIR-05: reveal deep forks on entry and navigation, leave analysis scroll alone")
{
    if (!gtk_init_check()) return;
    RanlsUir05Probe{}.deep();
}


TEST_CASE("UI-32: table stones follow the board, not ply parity")
{
    if (!gtk_init_check()) return;
    RanlsUir05Probe{}.loadedColours();
}

TEST_CASE("UIR-05: Vietnamese narrow switcher and annotations honor reduced motion")
{
    if (!gtk_init_check()) return;
    std::ifstream vi(I18N_VI_PATH);
    const std::string catalog((std::istreambuf_iterator<char>(vi)), {});
    i18n::setCatalogLoader([catalog](std::string_view code) { return code == "vi" ? catalog : ""; });
    struct Reset {
        ~Reset() { i18n::setLanguage("en"); i18n::setCatalogLoader(nullptr); }
    } reset;
    RanlsUir05Probe probe;
    REQUIRE(i18n::setLanguage("vi"));
    probe.translate();
}
