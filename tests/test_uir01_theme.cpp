#include "vendor/doctest.h"

#include "model/game_state.h"
#include "ui/board_view.h"
#include "ui/theme.h"
#include "ui/win_graph_view.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>

namespace {

struct ThemeSession {
    Glib::RefPtr<Gtk::CssProvider> provider = Gtk::CssProvider::create();

    ThemeSession()
    {
        provider->signal_parsing_error().connect(
            [](const auto &, const Glib::Error &error) {
                if (error.domain() == GTK_CSS_PARSER_ERROR)
                    FAIL_CHECK(error.what());
            });
        provider->load_from_path(STYLE_CSS_PATH);
        Gtk::StyleContext::add_provider_for_display(Gdk::Display::get_default(), provider,
                                                    GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    }

    ~ThemeSession()
    {
        theme::apply(AppTheme::System);
        Gtk::StyleContext::remove_provider_for_display(Gdk::Display::get_default(), provider);
    }
};

double luminance(const Gdk::RGBA &color)
{
    auto linear = [](double c) {
        return c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * linear(color.get_red()) + 0.7152 * linear(color.get_green())
           + 0.0722 * linear(color.get_blue());
}

double contrast(const Gdk::RGBA &a, const Gdk::RGBA &b)
{
    const double x = luminance(a), y = luminance(b);
    return (std::max(x, y) + 0.05) / (std::min(x, y) + 0.05);
}

}  // namespace

TEST_CASE("UIR-01: GTK and Cairo share legible colors through live theme changes")
{
    if (!gtk_init_check()) return;
    ThemeSession css;
    GameState game(15);
    BoardViewModel model(game);
    Gtk::Window window;
    Gtk::Box panel;
    panel.add_css_class("panel");
    BoardView board(model);
    WinGraphView graph;
    Gtk::Label rank("PV #1");
    rank.add_css_class("pv-index");
    panel.add_css_class("pv-view");
    panel.append(board);
    panel.append(graph);
    panel.append(rank);
    window.set_child(panel);
    window.present();

    for (auto mode : {AppTheme::System, AppTheme::Light, AppTheme::Dark, AppTheme::System}) {
        theme::apply(mode);
        while (g_main_context_iteration(nullptr, FALSE)) {}
        const auto surface = theme::color(graph, "ranls_surface");
        const auto workspace = theme::color(board, "ranls_workspace");
        const auto accent = theme::color(board, "ranls_accent");
        MESSAGE("scale " << board.get_scale_factor() << " surface " << surface.to_string()
                << " accent " << accent.to_string());
        if (mode == AppTheme::Light) CHECK(luminance(surface) > 0.75);
        if (mode == AppTheme::Dark) CHECK(luminance(surface) < 0.15);
        CHECK(rank.get_color() == accent);
        CHECK(contrast(board.get_color(), workspace) >= 4.5);
        CHECK(contrast(accent, workspace) >= 4.5);
        CHECK(contrast(graph.get_color(), surface) >= 4.5);
        double weakest = 21.0;
        for (auto role : {"ranls_focus", "ranls_graph_black", "ranls_graph_white",
                          "ranls_muted", "ranls_accent", "ranls_ready", "ranls_pending",
                          "ranls_error", "ranls_warning", "ranls_message",
                          "ranls_eval_good", "ranls_eval_neutral", "ranls_eval_bad"}) {
            CAPTURE(role);
            Gdk::RGBA resolved;
            REQUIRE(graph.get_style_context()->lookup_color(role, resolved));
            weakest = std::min(weakest, contrast(resolved, surface));
            CHECK(contrast(resolved, surface) >= 4.5);
        }
        MESSAGE("minimum surface contrast " << weakest << ", focus "
                << contrast(theme::color(graph, "ranls_focus"), surface));
        CHECK(contrast(theme::color(graph, "ranls_ink"), surface) >= 4.5);
        CHECK(contrast(theme::color(graph, "ranls_action"),
                       theme::color(graph, "ranls_on_action")) >= 4.5);
    }
}

TEST_CASE("UIR-01: symbolic icons keep their ink and cutouts")
{
    if (!gtk_init_check()) return;
    const auto directory = std::filesystem::path(STYLE_CSS_PATH).parent_path()
                           / "icons/scalable/actions";
    Gtk::Window window;
    const int scale = window.get_scale_factor();
    auto check = [&](const char *name, int inkX, int inkY, int clearX, int clearY) {
        CAPTURE(std::string(name));
        const auto path = directory / (std::string("ranls-") + name + "-symbolic.svg");
        const auto file = Gio::File::create_for_path(path.string());
        auto *icon = gtk_icon_paintable_new_for_file(file->gobj(), 16, scale);
        REQUIRE(icon);
        REQUIRE(GTK_IS_SYMBOLIC_PAINTABLE(icon));
        for (const auto &ink : {GdkRGBA{1, 0, 0, 1}, GdkRGBA{0, 0, 1, 1}}) {
            auto *snapshot = gtk_snapshot_new();
            gtk_symbolic_paintable_snapshot_symbolic(GTK_SYMBOLIC_PAINTABLE(icon), snapshot,
                                                     16, 16, &ink, 1);
            auto *node = gtk_snapshot_free_to_node(snapshot);
            REQUIRE(node);
            auto surface = Cairo::ImageSurface::create(Cairo::Surface::Format::ARGB32, 16, 16);
            auto cr = Cairo::Context::create(surface);
            gsk_render_node_draw(node, cr->cobj());
            gsk_render_node_unref(node);
            surface->flush();
            auto pixel = [&](int x, int y) {
                return reinterpret_cast<const std::uint32_t *>(
                    surface->get_data() + y * surface->get_stride())[x];
            };
            CHECK(pixel(inkX, inkY) == (ink.red ? 0xffff0000u : 0xff0000ffu));
            CHECK(pixel(clearX, clearY) == 0u);
        }
        g_object_unref(icon);
    };
    check("analysis", 7, 8, 0, 0);
    check("tree", 7, 9, 3, 3);
    check("line", 10, 4, 10, 8);
    check("history", 7, 6, 5, 7);
    check("terminal", 9, 10, 9, 6);
}
