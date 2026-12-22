#include "tree_node_view.h"
#include "theme.h"
#include "tree_labels.h"

#include <algorithm>
#include <numbers>

TreeNodeView::TreeNodeView()
    : clock_(drawArea_, [this](double dt) {
        bool running = halo_.advance(dt);
        drawArea_.queue_draw();
        return running;
    }, [this] {
        halo_.snap();
        drawArea_.queue_draw();
    })
{
    add_css_class("tree-node-view");
    set_policy(Gtk::PolicyType::AUTOMATIC, Gtk::PolicyType::AUTOMATIC);
    set_vexpand(true);
    set_hexpand(true);
    drawArea_.set_draw_func(sigc::mem_fun(*this, &TreeNodeView::onDraw));
    drawArea_.property_accessible_role() = Gtk::Accessible::Role::BUTTON;
    drawArea_.set_focusable(true);
    drawArea_.set_focus_on_click(false);
    // The window can retain the focused GObject beyond this C++ wrapper.
    drawArea_.property_has_focus().signal_changed().connect(sigc::track_object([this] {
        if (drawArea_.has_focus()) focusNode(selected_ >= 0 ? selected_ : 0);
        drawArea_.queue_draw();
    }, *this, drawArea_));

    auto keys = Gtk::EventControllerKey::create();
    keys->signal_key_pressed().connect(sigc::mem_fun(*this, &TreeNodeView::navigate), false);
    drawArea_.add_controller(keys);

    auto click = Gtk::GestureClick::create();
    click->set_button(GDK_BUTTON_PRIMARY);
    click->signal_released().connect([this](int, double x, double y) {
        const int index = hit(x, y);
        if (index < 0) return;
        drawArea_.grab_focus();
        signal_node_clicked.emit(nodes_[index].path);
    });
    drawArea_.add_controller(click);

    auto motion = Gtk::EventControllerMotion::create();
    motion->signal_motion().connect([this](double x, double y) {
        int index = hit(x, y);
        if (index == hoverIndex_) return;
        hoverIndex_ = index;
        if (index >= 0) signal_node_hovered.emit(nodes_[index].path);
        drawArea_.queue_draw();
    });
    motion->signal_leave().connect([this] {
        hoverIndex_ = -1;
        drawArea_.queue_draw();
    });
    drawArea_.add_controller(motion);
    set_child(drawArea_);
    // GTK would scroll to the origin of the full drawing area on focus.
    if (auto *viewport = dynamic_cast<Gtk::Viewport *>(get_child()))
        viewport->set_scroll_to_focus(false);
    signal_map().connect(sigc::mem_fun(*this, &TreeNodeView::revealSelection));
    // New bounds arrive at allocation, after update() or mapping a stack page.
    for (auto adj : {get_hadjustment(), get_vadjustment()})
        adj->signal_changed().connect(sigc::mem_fun(*this, &TreeNodeView::revealSelection));
}

int TreeNodeView::hit(double x, double y) const
{
    for (const auto &n : nodes_) {
        const double dx = x - n.col * cellW_;
        if (dx >= 0 && dx < cellW_ &&
            std::abs(y - cellH_ / 2 - n.row * cellH_) < cellH_ / 2.)
            return int(&n - nodes_.data());
    }
    return -1;
}

void TreeNodeView::revealSelection()
{
    if (pendingReveal_ || selected_ < 0) return;
    pendingReveal_ = true;
    Glib::signal_idle().connect_once(sigc::track_obj([this] {
        pendingReveal_ = false;
        reveal(drawArea_.has_focus() ? cursor_ : selected_);
    }, *this));
}

void TreeNodeView::reveal(int index)
{
    if (index < 0 || !get_mapped()) return;
    const auto &n = nodes_[index];
    const int x = n.col * cellW_, y = n.row * cellH_;
    get_hadjustment()->clamp_page(x, x + cellW_);
    get_vadjustment()->clamp_page(y, y + cellH_);
}

void TreeNodeView::focusNode(int index)
{
    if (nodes_.empty()) return;
    cursor_ = index;
    reveal(index);
    auto description = i18n::tr("Visual (All Branches)") + ", " + nodes_[index].label;
    gtk_accessible_update_property(GTK_ACCESSIBLE(drawArea_.gobj()),
                                   GTK_ACCESSIBLE_PROPERTY_LABEL, description.c_str(), -1);
    drawArea_.queue_draw();
}

bool TreeNodeView::navigate(guint key, guint, Gdk::ModifierType modifiers)
{
    if (cursor_ < 0 || (modifiers & Gtk::Accelerator::get_default_mod_mask()) != Gdk::ModifierType{})
        return false;
    const auto &n = nodes_[cursor_];
    if (key == GDK_KEY_Return || key == GDK_KEY_KP_Enter) {
        signal_node_clicked.emit(n.path);
        return true;
    }
    if (key == GDK_KEY_Up) {
        if (n.parentIndex >= 0) focusNode(n.parentIndex);
    } else if (key == GDK_KEY_Down) {
        int child = -1;
        for (int i = cursor_ + 1; i < int(nodes_.size()); ++i) {
            if (nodes_[i].parentIndex != cursor_) continue;
            if (child < 0 || nodes_[i].onPath) child = i;
        }
        if (child >= 0) focusNode(child);
    } else if (key == GDK_KEY_Left || key == GDK_KEY_Right) {
        int step = key == GDK_KEY_Left ? -1 : 1;
        for (int i = cursor_ + step; i >= 0 && i < int(nodes_.size()); i += step) {
            if (nodes_[i].row != n.row) continue;
            focusNode(i);
            break;
        }
    } else return false;
    return true;
}

void TreeNodeView::update(const TreeNode *root, const std::vector<Coord> &path, int boardSize)
{
    bool moved = path != currentPath_;
    currentPath_ = path;
    nodes_.clear();
    maxCol_ = maxRow_ = 0;
    hoverIndex_ = selected_ = -1;
    if (root) layoutTree(*root, -1, boardSize);
    drawArea_.set_size_request(std::max(220, (maxCol_ + 1) * cellW_),
                               std::max(90, (maxRow_ + 1) * cellH_));
    cursor_ = nodes_.empty() ? -1 : std::max(0, selected_);
    if (cursor_ < 0 || !drawArea_.has_focus()) {
        gtk_accessible_update_property(GTK_ACCESSIBLE(drawArea_.gobj()),
            GTK_ACCESSIBLE_PROPERTY_LABEL, i18n::tr("Visual (All Branches)").c_str(), -1);
    }
    if (moved && selected_ < 0) {
        get_hadjustment()->set_value(0);
        get_vadjustment()->set_value(0);
    }
    if (moved && selected_ >= 0) {
        halo_.pulse(motion::selection);
        clock_.update(true);
        revealSelection();
    }
    if (cursor_ >= 0 && drawArea_.has_focus()) focusNode(cursor_);
    drawArea_.queue_draw();
}

void TreeNodeView::layoutTree(const TreeNode &node, int parent, int boardSize)
{
    for (size_t i = 0; i < node.children.size(); ++i) {
        const auto &child = *node.children[i];
        if (i > 0) ++maxCol_;
        const int index = int(nodes_.size());
        const int row = parent < 0 ? 0 : nodes_[parent].row + 1;
        auto path = parent < 0 ? std::vector<Coord>{} : nodes_[parent].path;
        path.push_back(child.move);
        bool onPath = (parent < 0 || nodes_[parent].onPath) &&
                      row < int(currentPath_.size()) && currentPath_[row] == child.move;
        std::string label = std::to_string(row + 1) + ". " + tree_labels::coordinate(child.move, boardSize);
        if (child.hasBranches()) label += "   " + tree_labels::fork(child);
        if (onPath && row + 1 == int(currentPath_.size())) {
            selected_ = index;
            label += "   " + i18n::tr("Selected");
        }
        maxRow_ = std::max(row, maxRow_);
        nodes_.push_back({maxCol_, row, parent, onPath, std::move(path), std::move(label)});
        layoutTree(child, index, boardSize);
    }
}

void TreeNodeView::onDraw(const Cairo::RefPtr<Cairo::Context> &cr, int, int)
{
    if (nodes_.empty()) {
        if (drawArea_.has_focus()) {
            theme::source(cr, theme::color(drawArea_, "ranls_focus"));
            cr->set_line_width(2);
            cr->rectangle(2, 2, drawArea_.get_width() - 4, drawArea_.get_height() - 4);
            cr->stroke();
        }
        return;
    }
    const auto accent = theme::color(drawArea_, "ranls_accent");
    const auto branch = theme::color(drawArea_, "ranls_muted");
    const auto black = theme::color(drawArea_, "ranls_black_stone");
    const auto white = theme::color(drawArea_, "ranls_white_stone");
    const auto ink = theme::color(drawArea_, "ranls_ink");
    double left, top, right, bottom;
    cr->get_clip_extents(left, top, right, bottom);
    // Current-line edges go last so sibling curves cannot cover them.
    for (bool onPath : {false, true}) {
        for (const auto &n : nodes_) {
            if (n.parentIndex < 0 || n.onPath != onPath) continue;
            const auto &parent = nodes_[n.parentIndex];
            int x = padding + n.col * cellW_, y = cellH_ / 2 + n.row * cellH_;
            int start = padding + parent.col * cellW_;
            if (y < top || y - cellH_ > bottom || x < left || start > right) continue;
            theme::source(cr, onPath ? accent : branch);
            cr->set_line_width(onPath ? 2 : 1.5);
            if (!onPath) cr->set_dash(std::vector<double>{4, 3}, 0);
            cr->move_to(start, y - cellH_);
            cr->curve_to(start, y - cellH_ / 2, x, y - cellH_ / 2, x, y);
            cr->stroke();
            cr->unset_dash();
        }
    }
    for (int i = 0; i < int(nodes_.size()); ++i) {
        const auto &n = nodes_[i];
        int x = padding + n.col * cellW_, y = cellH_ / 2 + n.row * cellH_;
        if (y + cellH_ < top || y - cellH_ > bottom || x + cellW_ < left || x - cellW_ > right)
            continue;
        auto circle = [&](double r) { cr->arc(x, y, r, 0, 2 * std::numbers::pi); };
        theme::source(cr, n.row % 2 ? white : black);
        circle(radius);
        cr->fill();
        theme::source(cr, n.onPath || i == hoverIndex_ ? accent : branch);
        cr->set_line_width(i == hoverIndex_ ? 3 : n.onPath ? 2 : 1);
        circle(radius);
        cr->stroke();
        if (i == selected_) {
            circle(radius + 4);
            cr->stroke();
            theme::source(cr, accent, .35 * halo_.value());
            circle(radius + 7);
            cr->stroke();
        }
        if (i == cursor_ && drawArea_.has_focus()) {
            theme::source(cr, ink);
            cr->set_line_width(1);
            cr->rectangle(x - 14, y - cellH_ / 2 + 2, 28, cellH_ - 4);
            cr->stroke();
        }
    }
}
