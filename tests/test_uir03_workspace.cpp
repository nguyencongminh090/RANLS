#include "vendor/doctest.h"
#include "i18n/i18n.h"
#include "main_window.h"
#include "model/settings_storage.h"

#include <fstream>

namespace {
void settle()
{
    const auto deadline = g_get_monotonic_time() + 120000;
    while (g_get_monotonic_time() < deadline) {
        g_main_context_iteration(nullptr, FALSE);
        g_usleep(1000);
    }
}

struct Cleanup {
    std::filesystem::path file;
    ~Cleanup() { std::filesystem::remove(file); }
};
}

struct RanlsUir03Probe {
    MainWindow &w;

    void palette(const std::string &id)
    {
        for (const auto &item : w.paletteItems()) {
            if (item.entry.id == id) {
                item.run();
                return;
            }
        }
        FAIL("missing palette action: " << id);
    }

    void resize(int width, int height)
    {
        w.set_default_size(width, height);
        settle();
        CHECK(w.narrow_ == (width < 1000 || height < 700));
        CHECK(w.analysisPanel_.split().get_visible() == !w.narrow_);
        CHECK(w.logBar_.get_mapped());
        if (w.layout_.logs) {
            CHECK(w.drawer_.get_first_child() == &w.logBar_);
            CHECK(w.logBar_.get_next_sibling() == &w.bottomPanel_);
        }
        CHECK(w.boardView_.get_width() >= 240);
        CHECK(w.boardView_.get_height() >= 240);
    }

    void exercise()
    {
        w.present();
        settle();
        REQUIRE(w.applyLanguage("vi"));
        w.setReducedMotion(true);
        // Narrow GTK handles can claim clicks inside adjacent tab buttons.
        CHECK(w.analysisPanel_.split().get_wide_handle());
        CHECK(w.mainVPaned_.get_wide_handle());
        CHECK(w.mainHPaned_.get_wide_handle());
        w.analysisPanel_.setTreeCollapsed(true);
        w.mainHPaned_.set_position(590);
        settle();
        const double split = w.layout_.board;
        REQUIRE(split > .4);
        CHECK(w.moveLogLabel_.get_text() == "Nước đi (0)");
        CHECK(w.moveLog_.get_tooltip_text() == "Nhật ký nước đi (0)");
        CHECK(w.engineLogLabel_.get_text() == "Engine");
        CHECK(w.engineLog_.get_tooltip_text() == "Nhật ký engine");
        CHECK_FALSE(w.errorBadge_.get_visible());
        for (int i = 0; i < 2; ++i) {
            resize(926, 560);
            CHECK(w.more_.get_visible());
            CHECK(w.moveLog_.grab_focus());
            CHECK(w.logBar_.child_focus(Gtk::DirectionType::TAB_FORWARD));
            CHECK(w.engineLog_.has_focus());
            palette("act.move-log");
            settle();
            CHECK_FALSE(w.moveLogLabel_.get_layout()->is_ellipsized());
            CHECK(w.moveLog_.get_active());
            CHECK(w.bottomPanel_.get_current_page() == 0);
            w.lookup_action("show-engine-log")->activate();
            CHECK(w.engineLog_.get_active());
            CHECK_FALSE(w.moveLog_.get_active());
            CHECK(w.bottomPanel_.get_current_page() == 1);
            palette("act.engine-log");
            CHECK_FALSE(w.drawer_.get_visible());
            CHECK(w.logBar_.get_parent() == &w.side_);
            CHECK(w.engineLog_.has_focus());
            CHECK(w.collapse_.get_tooltip_text() == "Mở rộng nhật ký");
            g_signal_emit_by_name(w.collapse_.gobj(), "clicked");
            CHECK(w.engineLog_.get_active());
            CHECK(w.engineLog_.has_focus());
            CHECK(w.collapse_.get_tooltip_text() == "Thu gọn nhật ký");
            resize(1280, 800);
            CHECK(w.drawer_.get_parent() == &w.mainVPaned_);
            w.lookup_action("show-analysis-panel")->activate();
            CHECK(w.rail_.get_visible());
            CHECK(w.drawer_.get_first_child() == &w.logBar_);
            w.lookup_action("show-bottom-panel")->activate();
            CHECK(w.logBar_.get_parent() == &w.rootBox_);
            w.lookup_action("show-bottom-panel")->activate();
            palette("act.analysis-panel");
            CHECK(w.drawer_.get_first_child() == &w.logBar_);
            w.lookup_action("show-bottom-panel")->activate();
            CHECK(w.logBar_.get_parent() == &w.side_);
            resize(1600, 1000);
            CHECK(w.layout_.board == doctest::Approx(split));
        }
        resize(926, 560);
        palette("act.engine-log");
        palette("act.analysis-panel");
        settle();
        w.close();
        settle();
    }

    void reopened()
    {
        w.present();
        settle();
        CHECK(w.narrow_);
        CHECK(w.analysisPanel_.treeCollapsed());
        CHECK(w.rail_.get_visible());
        CHECK(w.engineLog_.get_active());
        CHECK(w.bottomPanel_.get_current_page() == 1);
        w.lookup_action("show-analysis-panel")->activate();
        CHECK(w.side_.get_visible());
        w.hide();
    }
};

TEST_CASE("UIR-03: restore split and drawer after resizing, folding and reopening")
{
    if (!gtk_init_check()) return;
    const auto path = SettingsStorage::settingsFilePath().parent_path() / "rapfi-gui.ui";
    REQUIRE_FALSE(std::filesystem::exists(path));
    Cleanup cleanup{path};
    std::ifstream vi(I18N_VI_PATH);
    const std::string catalog((std::istreambuf_iterator<char>(vi)), {});
    i18n::setCatalogLoader([catalog](std::string_view code) { return code == "vi" ? catalog : ""; });
    {
        MainWindow window;
        RanlsUir03Probe{window}.exercise();
    }
    auto saved = ui_preferences::loadLayout(path);
    CHECK(saved.width == 926);
    CHECK(saved.height == 560);
    CHECK(saved.board > .4);
    CHECK_FALSE(saved.analysis);
    CHECK(saved.treeCollapsed);
    {
        MainWindow window;
        RanlsUir03Probe{window}.reopened();
    }
    i18n::setLanguage("en");
    i18n::setCatalogLoader(nullptr);
}

TEST_CASE("UIR-03: invalid stored dimensions and fractions default independently")
{
    const auto path = std::filesystem::temp_directory_path()
                      / ("ranls-" + std::to_string(g_get_monotonic_time()) + ".ui");
    Cleanup cleanup{path};
    std::ofstream(path) << "[Layout]\nWidth=-1\nHeight=999999\nBoard=nan\nUpper=1\nContent=0\nLogs=true\n";
    const auto layout = ui_preferences::loadLayout(path);
    CHECK(layout.width == 1280);
    CHECK(layout.height == 800);
    CHECK(layout.board == 0);
    CHECK(layout.upper == .65);
    CHECK(layout.content == .72);
    CHECK(layout.logs);
    REQUIRE(ui_preferences::saveReducedMotion(path, true));
    REQUIRE(ui_preferences::saveLayout(path, layout));
    CHECK(ui_preferences::reducedMotion(path));
    CHECK(ui_preferences::loadLayout(path).logs);
    CHECK_FALSE(ui_preferences::saveLayout(path / "nested", layout));
}

TEST_CASE("UIR-03: destroying a mapped window unmaps it while child wrappers are alive")
{
    if (!gtk_init_check()) return;
    bool unmappedWithChild = false;
    {
        MainWindow window;
        window.present();
        settle();
        REQUIRE(window.get_mapped());
        // A slot tracked by the root box disconnects when its C++ wrapper dies.
        // This checks ordering independently of where the pointer happens to be.
        window.signal_unmap().connect(sigc::track_obj(
            [&] { unmappedWithChild = true; }, *window.get_child()));
    }
    CHECK(unmappedWithChild);
}
