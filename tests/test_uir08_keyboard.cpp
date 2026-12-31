#include "vendor/doctest.h"

#include "i18n/i18n.h"
#include "i18n/i18n_resource.h"
#include "model/game_state.h"
#include "ui/board_view.h"
#include "ui/engine_status.h"
#include "ui/tree_node_view.h"
#include "ui/win_graph_view.h"

#include <fstream>
#include <limits>
#include <sstream>

/// Draws the board through BoardView and looks at the top edge of a cell.
struct RanlsUi27Probe {
    static bool square(BoardView &board, Coord c)
    {
        constexpr int size = 600;
        auto surface = Cairo::ImageSurface::create(Cairo::ImageSurface::Format::ARGB32, size, size);
        board.onDraw(Cairo::Context::create(surface), size, size);
        surface->flush();
        const auto geo = board.renderer_.computeGeometry(size, size);
        const int x = static_cast<int>(geo.marginLeft + (c.x + 0.25) * geo.cellSize);
        const int y = static_cast<int>(geo.marginTop + c.y * geo.cellSize);
        for (int dy = -2; dy <= 2; ++dy) {
            const auto *row = surface->get_data() + (y + dy) * surface->get_stride();
            const auto pixel = reinterpret_cast<const uint32_t *>(row)[x] & 0xFFFFFF;
            if (pixel == 0) return true;   // the black stroke; nothing else there is black
        }
        return false;
    }
};

namespace {
bool press(Gtk::Widget &widget, guint key, GdkModifierType modifiers = {})
{
    auto *controllers = gtk_widget_observe_controllers(widget.gobj());
    gboolean handled = FALSE;
    for (guint i = 0; !handled && i < g_list_model_get_n_items(controllers); ++i) {
        auto *controller = g_list_model_get_item(controllers, i);
        if (GTK_IS_EVENT_CONTROLLER_KEY(controller))
            g_signal_emit_by_name(controller, "key-pressed", key, 0u, modifiers, &handled);
        g_object_unref(controller);
    }
    g_object_unref(controllers);
    return handled;
}

void checkName(Gtk::Widget &widget, const char *expected)
{
    // An AT context is explicitly disabled in some headless CI runs.
    if (g_strcmp0(g_getenv("GTK_A11Y"), "test") != 0) return;
    auto *actual = gtk_test_accessible_check_property(GTK_ACCESSIBLE(widget.gobj()),
                                                       GTK_ACCESSIBLE_PROPERTY_LABEL, expected);
    CHECK_MESSAGE(actual == nullptr, "Expected ", expected, ", got ", actual ? actual : "");
    g_free(actual);
}

void settleKeyboard()
{
    const auto until = g_get_monotonic_time() + 100000;
    while (g_get_monotonic_time() < until) {
        g_main_context_iteration(nullptr, FALSE);
        g_usleep(1000);
    }
}
}

TEST_CASE("UIR-08: arrow exploration and activation share the mounted board and graph signals")
{
    if (!gtk_init_check()) return;
    GameState game(15);
    BoardViewModel model(game);
    model.update();
    Gtk::Window window;
    Gtk::Box box(Gtk::Orientation::VERTICAL);
    BoardView board(model);
    WinGraphView graph;
    board.setReducedMotion(true);
    graph.setReducedMotion(true);
    window.set_child(box);
    box.append(board);
    box.append(graph);
    int plays = 0, jump = -1;
    Coord played;
    board.signal_move_clicked.connect([&](Coord c) { ++plays; played = c; });
    graph.signal_move_jumped.connect([&](int index) { jump = index; });
    window.present();
    settleKeyboard();

    REQUIRE(board.grab_focus());
    REQUIRE(board.has_focus());
    CHECK(board.get_accessible_role() == Gtk::Accessible::Role::BUTTON);
    CHECK_FALSE(press(board, GDK_KEY_Left, GDK_CONTROL_MASK));
    CHECK_FALSE(press(board, GDK_KEY_Escape));
    CHECK(press(board, GDK_KEY_Right));
    CHECK(press(board, GDK_KEY_Up));
    CHECK(plays == 0);
    checkName(board, "Game board, I9, Empty");
    CHECK(press(board, GDK_KEY_Return));
    CHECK(plays == 1);
    CHECK(played == Coord{8, 6});
    game.newGame(5);
    model.update();
    board.queueRedraw();
    for (int n = 0; n < 6; ++n) CHECK(press(board, GDK_KEY_Down));
    CHECK(press(board, GDK_KEY_KP_Enter));
    CHECK(played == Coord{2, 4});
    CHECK(plays == 2);

    REQUIRE(graph.grab_focus());
    CHECK(graph.get_accessible_role() == Gtk::Accessible::Role::BUTTON);
    CHECK_FALSE(press(graph, GDK_KEY_Return));
    const double gap = std::numeric_limits<double>::quiet_NaN();
    graph.setData({0.4, gap, 0.8}, {}, 2, WinGraphMode::SingleSide);
    CHECK_FALSE(press(graph, GDK_KEY_Escape));
    CHECK_FALSE(press(graph, GDK_KEY_Left, GDK_CONTROL_MASK));
    CHECK(press(graph, GDK_KEY_Left));
    graph.setData({0.4, gap, 0.9}, {}, 2, WinGraphMode::SingleSide);
    settleKeyboard();
    CHECK(jump == -1);
    checkName(graph, "Win rate graph, Move 2  (no eval)");
    i18n::setCatalogLoader([](std::string_view) {
        std::ifstream input(I18N_VI_PATH);
        std::ostringstream data;
        data << input.rdbuf();
        return data.str();
    });
    CHECK(i18n::setLanguage("vi"));
    board.retranslate();
    graph.retranslate();
    checkName(board, "Bàn cờ");
    checkName(graph, "Biểu đồ tỷ lệ thắng, Nước 2  (chưa có đánh giá)");
    i18n::setCatalogLoader(nullptr);
    i18n::setLanguage("en");
    graph.retranslate();
    CHECK(press(graph, GDK_KEY_Return));
    CHECK(jump == 1);
    graph.setData({0.3}, {}, 0, WinGraphMode::SingleSide);
    CHECK(press(graph, GDK_KEY_Right));
    CHECK(press(graph, GDK_KEY_KP_Enter));
    CHECK(jump == 0);
    graph.setData({}, {}, -1, WinGraphMode::SingleSide);
    CHECK_FALSE(press(graph, GDK_KEY_Left));
    window.hide();
}

TEST_CASE("UI-27: the board cursor appears with arrow keys and hides for the mouse")
{
    if (!gtk_init_check()) return;
    GameState game(15);
    BoardViewModel model(game);
    model.update();
    Gtk::Window window;
    Gtk::Box box;
    BoardView board(model);
    Gtk::Button other("Other");
    board.setReducedMotion(true);
    window.set_child(box);
    box.append(board);
    box.append(other);
    int plays = 0;
    board.signal_move_clicked.connect([&](Coord) { ++plays; });
    window.present();
    settleKeyboard();
    REQUIRE(board.grab_focus());
    REQUIRE(board.has_focus());

    // Focus alone (the state right after startup): nothing drawn, nothing played.
    CHECK_FALSE(RanlsUi27Probe::square(board, {7, 7}));
    press(board, GDK_KEY_Return);
    CHECK(plays == 0);

    CHECK(press(board, GDK_KEY_Right));
    CHECK(RanlsUi27Probe::square(board, {8, 7}));
    CHECK(press(board, GDK_KEY_Return));
    CHECK(plays == 1);

    // Moving the pointer to another cell hands the board back to the mouse.
    auto *controllers = gtk_widget_observe_controllers(GTK_WIDGET(board.gobj()));
    for (guint i = 0; i < g_list_model_get_n_items(controllers); ++i) {
        auto *controller = g_list_model_get_item(controllers, i);
        if (GTK_IS_EVENT_CONTROLLER_MOTION(controller))
            g_signal_emit_by_name(controller, "motion", board.get_width() / 2., board.get_height() / 2.);
        g_object_unref(controller);
    }
    g_object_unref(controllers);
    CHECK_FALSE(RanlsUi27Probe::square(board, {8, 7}));
    press(board, GDK_KEY_Return);
    CHECK(plays == 1);

    // Losing focus hides it too, and returning does not bring it back.
    CHECK(press(board, GDK_KEY_Left));
    REQUIRE(other.grab_focus());
    REQUIRE(board.grab_focus());
    CHECK_FALSE(RanlsUi27Probe::square(board, {7, 7}));
    window.hide();
}

TEST_CASE("UIR-08: Tab crosses wrapped controls and skips hidden engine actions")
{
    if (!gtk_init_check()) return;
    Gtk::Window window;
    Gtk::Box box(Gtk::Orientation::VERTICAL);
    Gtk::Button before("Before"), after("After");
    EngineStatusView status;
    box.append(before);
    box.append(status);
    box.append(after);
    window.set_child(box);
    window.present();
    settleKeyboard();

    std::vector<std::string> readouts;
    auto traverse = [&](Gtk::DirectionType direction, Gtk::Button &first, Gtk::Button &last) {
        readouts.clear();
        REQUIRE(first.grab_focus());
        for (int i = 0; i < 12 && !last.has_focus(); ++i) {
            auto *prior = window.get_focus();
            REQUIRE(window.child_focus(direction));
            REQUIRE(window.get_focus() != prior);
            if (i == 0) CHECK_FALSE(last.has_focus());
            if (auto *label = dynamic_cast<Gtk::Label *>(window.get_focus()))
                readouts.push_back(label->get_text());
        }
        REQUIRE(last.has_focus());
    };
    traverse(Gtk::DirectionType::TAB_FORWARD, before, after);
    traverse(Gtk::DirectionType::TAB_BACKWARD, after, before);
    status.setEngineState(EngineController::EngineState::Analyzing);
    EngineStatus data;
    data.nodes = 2000001;
    data.nps = 381234;
    data.timeMs = 5512;
    status.update(data, {}, 15);
    settleKeyboard();
    // Focus replaces each compact metric with its exact value.
    traverse(Gtk::DirectionType::TAB_FORWARD, before, after);
    CHECK(readouts == std::vector<std::string>{"2000001", "381234/s", "5512ms"});
    traverse(Gtk::DirectionType::TAB_BACKWARD, after, before);
    CHECK(readouts == std::vector<std::string>{"5512ms", "381234/s", "2000001"});
    window.hide();
}

TEST_CASE("UIR-08: the window can outlive a focused workspace wrapper")
{
    if (!gtk_init_check()) return;
    GameState game(15);
    game.makeMove({7, 7});
    BoardViewModel model(game);
    model.update();
    for (int focused : {0, 1, 2, 3}) {
        CAPTURE(focused);
        Gtk::Window window;
        Gtk::Box box;
        BoardView board(model);
        WinGraphView graph;
        TreeNodeView tree;
        tree.update(game.tree().root(), game.currentPath(), 15);
        box.append(board);
        box.append(graph);
        box.append(tree);
        EngineStatusView status;
        EngineStatus data;
        data.nodes = 2000001;
        status.update(data, {}, 15);
        box.append(status);
        window.set_child(box);
        window.present();
        settleKeyboard();
        if (focused == 0) REQUIRE(board.grab_focus());
        else if (focused == 1) REQUIRE(graph.grab_focus());
        else if (focused == 2) REQUIRE(tree.child_focus(Gtk::DirectionType::TAB_FORWARD));
        else {
            // Backward traversal enters the strip at its last readout.
            REQUIRE(status.child_focus(Gtk::DirectionType::TAB_BACKWARD));
            REQUIRE(dynamic_cast<Gtk::Label *>(window.get_focus()));
        }
        // Leave the window mapped. GTK notifies the last focused widget on
        // unmap, after the stack-allocated child wrappers have been destroyed.
    }
}

TEST_CASE("UIR-08: compact engine controls retain names, focus and Auto state")
{
    if (!gtk_init_check()) return;
    using State = EngineController::EngineState;
    Gtk::Window window;
    Gtk::Box box(Gtk::Orientation::VERTICAL);
    Gtk::Button before("Before");
    EngineStatusView strip;
    box.append(before);
    box.append(strip);
    window.set_child(box);
    window.set_default_size(520, 180);
    window.present();
    settleKeyboard();

    auto nextButton = [&](const char *name) {
        REQUIRE(window.child_focus(Gtk::DirectionType::TAB_FORWARD));
        auto *button = dynamic_cast<Gtk::Button *>(window.get_focus());
        REQUIRE(button);
        CHECK(button->get_tooltip_text() == name);
        checkName(*button, name);
        return button;
    };
    auto caption = [](Gtk::Button *button) {
        auto *row = button->get_child();
        REQUIRE(row);
        auto *icon = dynamic_cast<Gtk::Image *>(row->get_first_child());
        REQUIRE(icon);
        CHECK(icon->get_mapped());
        auto *label = dynamic_cast<Gtk::Label *>(row->get_last_child());
        REQUIRE(label);
        return label;
    };
    REQUIRE(before.grab_focus());
    auto *startButton = nextButton("Start Engine");
    auto *start = caption(startButton);
    CHECK(start->get_text() == "Start");
    CHECK(start->get_mapped());
    auto *mode = dynamic_cast<Gtk::ToggleButton *>(
        nextButton("Analyze Mode: continuously analyse every position"));
    REQUIRE(mode);
    auto *label = caption(mode);
    CHECK(label->get_text() == "Auto");
    strip.setAnalyzeModeActive(true);
    window.set_default_size(260, 180);
    settleKeyboard();
    CHECK_FALSE(start->get_mapped());
    CHECK_FALSE(label->get_mapped());
    CHECK(mode->has_focus());
    CHECK(mode->get_active());

    strip.setEngineState(State::Idle);
    settleKeyboard();
    REQUIRE(before.grab_focus());
    auto *stop = caption(nextButton("Stop Engine"));
    auto *reload = caption(nextButton("Reload Engine"));
    CHECK_FALSE(startButton->get_mapped());
    CHECK_FALSE(stop->get_mapped());
    CHECK_FALSE(reload->get_mapped());
    CHECK_FALSE(label->get_mapped());

    window.set_default_size(520, 180);
    settleKeyboard();
    CHECK(stop->get_text() == "Stop");
    CHECK(reload->get_text() == "Reload");
    for (auto *text : {stop, reload, label}) {
        CHECK(text->get_mapped());
        CHECK_FALSE(text->get_layout()->is_ellipsized());
    }
    CHECK(mode->get_active());

    auto provider = Gtk::CssProvider::create();
    provider->load_from_resource("/org/ranls/style.css");
    Gtk::StyleContext::add_provider_for_display(window.get_display(), provider,
                                                 GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    // At a width just below the full Vietnamese row, starting analysis
    // must not move the Auto button out from under the pointer.
    i18n::setCatalogLoader(i18n::loadBundledCatalogText);
    CHECK(i18n::setLanguage("vi"));
    strip.retranslate();
    strip.setEngineState(State::Analyzing);
    settleKeyboard();
    int minimum, natural, a, b;
    strip.measure(Gtk::Orientation::HORIZONTAL, -1, minimum, natural, a, b);
    CHECK(label->get_text() == "Tự động");
    window.set_default_size(natural - 1, 180);
    settleKeyboard();
    const bool showing = label->get_mapped();
    CHECK_FALSE(showing);
    strip.setEngineState(State::Idle);
    settleKeyboard();
    CHECK(label->get_mapped() == showing);
    CHECK(reload->get_mapped() == showing);
    Gtk::StyleContext::remove_provider_for_display(window.get_display(), provider);
    i18n::setCatalogLoader(nullptr);
    i18n::setLanguage("en");
    strip.retranslate();

    strip.setEngineState(State::Starting);
    strip.setEngineState(State::NotStarted);
    window.set_default_size(520, 180);
    settleKeyboard();
    REQUIRE(before.grab_focus());
    CHECK(caption(nextButton("Reconnect"))->get_text() == "Reconnect");
    auto *settings = caption(nextButton("Settings"));
    CHECK(settings->get_text() == "Settings");
    CHECK(settings->get_mapped());
    CHECK(label->get_mapped());
    CHECK(mode->get_active());
    window.set_default_size(260, 180);
    settleKeyboard();
    CHECK_FALSE(start->get_mapped());
    CHECK_FALSE(settings->get_mapped());
    CHECK_FALSE(label->get_mapped());
    window.hide();
}
