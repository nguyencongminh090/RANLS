#pragma once

#include "motion.h"

// Clip the allocated content from the panel edge. Unlike animating the Paned
// divider, this never changes the saved split or reflows live text every tick.
class WorkspacePane : public Gtk::Box {
public:
    explicit WorkspacePane(bool fromRight)
        : Glib::ObjectBase("RanlsWorkspacePane")
        , Gtk::Box(Gtk::Orientation::VERTICAL)
        , fromRight_(fromRight)
        , clock_(*this, [this](double dt) {
            bool active = progress_.advance(dt);
            paint();
            return active;
        }, [this] {
            progress_.snap();
            paint();
        })
    {
        set_visible(false);
    }

    void reveal(bool show)
    {
        if (show == open_) return;
        open_ = show;
        set_can_target(show);
        if (show) set_visible(true);
        progress_.to(show ? 1 : 0, show ? motion::panelOpen : motion::panelClose);
        clock_.update(progress_.active());
    }

    void setReduced(bool reduced) { clock_.setReduced(reduced); }

private:
    void paint()
    {
        if (!open_ && !progress_.active()) set_visible(false);
        queue_draw();
    }

    void snapshot_vfunc(const Glib::RefPtr<Gtk::Snapshot> &snapshot) override
    {
        if (!progress_.active()) {
            Gtk::Box::snapshot_vfunc(snapshot);
            return;
        }
        float width = get_width(), height = get_height();
        float x = fromRight_ ? width * (1 - progress_.value()) : 0;
        float y = fromRight_ ? 0 : height * (1 - progress_.value());
        graphene_rect_t clip;
        graphene_rect_init(&clip, x, y, width - x, height - y);
        gtk_snapshot_push_clip(snapshot->gobj(), &clip);
        Gtk::Box::snapshot_vfunc(snapshot);
        snapshot->pop();
    }

    bool fromRight_;
    bool open_ = false;
    motion::Curve progress_;
    motion::Clock clock_;
};
