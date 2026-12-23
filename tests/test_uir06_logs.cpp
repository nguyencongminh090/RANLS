#include "vendor/doctest.h"
#include "main_window.h"
#include "i18n/i18n.h"

#include <fstream>
#include <string>
#include <vector>

namespace {
void settle()
{
    const auto deadline = g_get_monotonic_time() + 160000;
    while (g_get_monotonic_time() < deadline) {
        g_main_context_iteration(nullptr, FALSE);
        g_usleep(1000);
    }
}
}

struct RanlsUir06Probe {
    MainWindow w;
    BottomPanel &panel = w.bottomPanel_;

    std::vector<std::string> captionTexts()
    {
        std::vector<std::string> out;
        for (auto &part : w.captionParts_)
            if (part.get_visible()) out.push_back(part.get_text());
        return out;
    }

    void checkCaption()
    {
        REQUIRE(captionTexts().size() == 2);
        CHECK(captionTexts()[0] == "Black to move");
        REQUIRE(w.gameState_.makeMove({7, 7}));
        const auto texts = captionTexts();
        REQUIRE(texts.size() == 3);
        CHECK(texts[0] == "White to move");
        CHECK(texts[2] == "Move 1 H8");

        // Worst case: all five facts, Vietnamese, smallest window.
        std::ifstream vi(I18N_VI_PATH);
        const std::string catalog((std::istreambuf_iterator<char>(vi)), {});
        i18n::setCatalogLoader([catalog](std::string_view code) { return code == "vi" ? catalog : ""; });
        REQUIRE(w.applyLanguage("vi"));
        w.setReducedMotion(true);
        auto view = w.gameState_.viewConfig();
        view.analyzeMode = true;
        w.gameState_.setViewConfig(view);
        auto match = w.gameState_.matchConfig();
        match.enginePlays = EnginePlaysSide::White;
        w.gameState_.setMatchConfig(match);
        w.set_default_size(926, 560);
        w.present();
        w.updateCaption();
        settle();
        CHECK(captionTexts().size() == 5);
        CHECK(w.caption_.get_width() <= w.boardColumn_.get_width());
        for (auto &part : w.captionParts_) {
            MESSAGE(part.get_text().raw(), " lines=", part.get_layout()->get_line_count());
            CHECK(part.get_layout()->get_line_count() == 1);
        }
        MESSAGE("window ", w.get_width(), "x", w.get_height(), " board column ", w.boardColumn_.get_width());
        w.applyLanguage("en");
        i18n::setCatalogLoader({});
    }

    void checkDrawer()
    {
        w.setReducedMotion(true);
        w.present();
        w.setLog(false, false);
        settle();
        REQUIRE(w.gameState_.makeMove({7, 7}));
        CHECK(w.moveLogLabel_.get_text() == "Moves (1)");
        CHECK(w.moveLog_.get_tooltip_text() == "Move Log (1)");
        CHECK(w.engineLogLabel_.get_text() == "Engine");
        CHECK_FALSE(w.errorBadge_.get_visible());
        CHECK(panel.moveLogView_.get_buffer()->get_text() == "1. H8 ");

        auto buf = panel.engineLogView_.get_buffer();
        int changes = 0;
        sigc::connection changed = buf->signal_changed().connect([&] { ++changes; });
        panel.appendRecv("Output", "");
        panel.appendSend("START 15");
        panel.appendRecv("Error", "bad path");
        settle();
        changed.disconnect();
        CHECK(changes == 1);
        CHECK_FALSE(w.drawer_.get_visible());
        CHECK(w.engineLog_.get_tooltip_text() == "Engine Log (1 error)");
        CHECK(w.errorBadge_.get_mapped());
        CHECK(w.errorBadge_.get_text() == "1");

        const int split = w.mainHPaned_.get_position();
        w.mainHPaned_.set_position(w.mainHPaned_.get_width() - 260);
        settle();
        CHECK_FALSE(w.moveLogLabel_.get_mapped());
        CHECK_FALSE(w.engineLogLabel_.get_mapped());
        CHECK_FALSE(w.analysisPanel_.visualTabLabel_.get_visible());
        CHECK_FALSE(w.analysisPanel_.tableTabLabel_.get_visible());
        CHECK(w.errorBadge_.get_mapped());
        w.mainHPaned_.set_position(split);
        settle();
        CHECK(w.moveLogLabel_.get_mapped());
        CHECK(w.engineLogLabel_.get_mapped());
        CHECK(w.analysisPanel_.visualTabLabel_.get_mapped());
        CHECK(w.analysisPanel_.tableTabLabel_.get_mapped());

        w.lookup_action("show-engine-log")->activate();
        settle();
        CHECK(panel.get_current_page() == 1);
        buf->select_range(buf->begin(), buf->end());
        auto clipboard = w.get_clipboard();
        buf->copy_clipboard(clipboard);
        auto copied = std::make_shared<Glib::ustring>();
        clipboard->read_text_async([clipboard, copied](const auto &result) {
            *copied = clipboard->read_text_finish(result);
        });
        settle();
        CHECK(*copied == "\nSTART 15\nbad path");

        w.lookup_action("show-move-log")->activate();
        CHECK(panel.get_current_page() == 0);
        w.lookup_action("show-move-log")->activate();
        CHECK_FALSE(w.drawer_.get_visible());
        CHECK(w.moveLog_.has_focus());

        for (int i = 0; i < 5002; ++i)
            panel.appendRecv("Output", std::to_string(i));
        panel.flushPending();
        CHECK(buf->get_line_count() == 5000);
        CHECK(buf->get_text().raw().starts_with("2\n3\n"));
        CHECK(buf->get_text().raw().ends_with("\n5001"));
        CHECK(w.engineLog_.get_tooltip_text() == "Engine Log");
        CHECK_FALSE(w.errorBadge_.get_visible());
        panel.appendRecv("Error", "again");
        panel.flushPending();
        CHECK(panel.retainedErrors() == 1);
        CHECK(buf->get_line_count() == 5000);
        CHECK(buf->get_text().raw().starts_with("3\n4\n"));
        panel.appendRecv("Error", "another error");
        panel.flushPending();
        CHECK(w.errorBadge_.get_text() == "2");
        CHECK(w.engineLog_.get_tooltip_text() == "Engine Log (2 errors)");
        panel.appendSend("queued");
        panel.clearEngineLog();
        settle();
        CHECK(buf->get_char_count() == 0);
        CHECK(panel.gutterArea_.has_css_class("empty"));
        panel.appendSend("START 15");
        panel.flushPending();
        CHECK_FALSE(panel.gutterArea_.has_css_class("empty"));
        panel.clearEngineLog();
        CHECK_FALSE(w.errorBadge_.get_visible());
        CHECK(w.moveLogLabel_.get_text() == "Moves (1)");
    }

    void checkNotice()
    {
        auto &analysis = w.analysisPanel_;
        analysis.showEngineCrashBanner("engine");
        const auto failure = analysis.crashBannerLabel_.get_text();
        w.controller_.signal_custom_action.emit({"toast", {"Strong move"}});
        CHECK(w.notice_.get_text() == "Strong move");
        // The notice expires, so the message must also stay in the log.
        panel.flushPending();
        CHECK(panel.engineLogView_.get_buffer()->get_text() == "Strong move");
        CHECK(panel.retainedErrors() == 0);
        CHECK(analysis.crashBannerLabel_.get_text() == failure);
        CHECK(analysis.crashBannerRevealer_.get_visible());
        g_signal_emit_by_name(analysis.dismissBtn_->gobj(), "clicked");
        CHECK_FALSE(analysis.crashBannerRevealer_.get_visible());
        w.notice_.dismiss();

        w.setReducedMotion(false);
        w.notice_.post("first");
        w.notice_.post("replacement");
        w.setReducedMotion(true);
        CHECK(w.notice_.get_visible());
        CHECK(w.notice_.get_opacity() == 1);
        CHECK_FALSE(w.notice_.get_can_target());
        CHECK(w.notice_.get_text() == "replacement");
        w.notice_.dismiss();
        CHECK_FALSE(w.notice_.get_visible());

        std::ifstream vi(I18N_VI_PATH);
        const std::string catalog((std::istreambuf_iterator<char>(vi)), {});
        i18n::setCatalogLoader([catalog](std::string_view code) { return code == "vi" ? catalog : ""; });
        w.applyLanguage("vi");
        CHECK(w.engineLog_.get_tooltip_text() == "Nhật ký engine");
        CHECK_FALSE(w.errorBadge_.get_visible());
        w.notice_.post(i18n::tr("Game saved"));
        CHECK(w.notice_.get_text() == "Đã lưu ván");
        w.applyLanguage("en");
        i18n::setCatalogLoader({});
        CHECK_FALSE(w.notice_.get_visible());
        w.notice_.post("last");
        w.hide();
        CHECK_FALSE(w.notice_.get_visible());
    }
};

TEST_CASE("UIR-06: folded counters, batched clipboard text, eviction and nonmodal notices")
{
    if (!gtk_init_check()) return;
    RanlsUir06Probe probe;
    probe.checkDrawer();
    probe.checkNotice();
}

// UI-28: the board caption shows one label per fact, never a separator chain.
TEST_CASE("UI-28: caption facts are separate labels")
{
    RanlsUir06Probe probe;
    probe.checkCaption();
}
