// PROTO-09: SearchOverlayAnimator — the eased copy of the live search overlay
// that BoardView draws. Pure logic (no GTK, no clock), driven here with
// explicit time steps.

#include "vendor/doctest.h"

#include "model/search_overlay_animator.h"

#include <string>
#include <vector>

namespace {

using Mark = BoardViewModel::SearchOverlayMark;

Mark tag(Coord pos, const std::string &label, double winrate, bool best = false) {
    Mark m;
    m.pos     = pos;
    m.kind    = Mark::Kind::Tag;
    m.label   = label;
    m.winrate = winrate;
    m.isBest  = best;
    return m;
}

/// Run the animation to rest in 60 Hz frames; returns the frames it took.
int settle(SearchOverlayAnimator &a) {
    int frames = 0;
    while (a.animating() && frames < 600) {
        a.advance(1.0 / 60.0);
        ++frames;
    }
    return frames;
}

const Coord kA{6, 8}, kB{7, 9};

}  // namespace

TEST_CASE("UI-29 animator: a new mark appears at once, without a fade-in") {
    SearchOverlayAnimator a;
    a.setTarget({tag(kA, "28%", 0.28)});
    REQUIRE(a.shown().size() == 1);
    CHECK(a.shown()[0].alpha == doctest::Approx(1.0));
    CHECK(a.shown()[0].label == "28%");
    CHECK_FALSE(a.animating());
}

TEST_CASE("PROTO-09 animator: a winrate tag counts to its new value, never jumps") {
    SearchOverlayAnimator a;
    a.setTarget({tag(kA, "28%", 0.28)});
    settle(a);

    a.setTarget({tag(kA, "43%", 0.43)});
    // Target adopted, but what is on screen is still the old number.
    CHECK(a.shown()[0].label == "28%");
    CHECK(a.shown()[0].alpha == doctest::Approx(1.0));
    CHECK(a.animating());

    double prev = a.shown()[0].winrate;
    bool   sawIntermediate = false;
    for (int i = 0; i < 120 && a.animating(); ++i) {
        a.advance(1.0 / 60.0);
        const double now = a.shown()[0].winrate;
        CHECK(now >= prev);            // monotonic: no overshoot, no bounce
        CHECK(now <= 0.43 + 1e-9);
        if (a.shown()[0].label != "28%" && a.shown()[0].label != "43%") sawIntermediate = true;
        prev = now;
    }
    CHECK(sawIntermediate);
    CHECK_FALSE(a.animating());
    CHECK(a.shown()[0].winrate == doctest::Approx(0.43));
    CHECK(a.shown()[0].label == "43%");
}

TEST_CASE("PROTO-09 animator: a retargeted value keeps counting from where it is") {
    SearchOverlayAnimator a;
    a.setTarget({tag(kA, "20%", 0.20)});
    settle(a);
    a.setTarget({tag(kA, "60%", 0.60)});
    a.advance(0.05);
    const double mid = a.shown()[0].winrate;
    REQUIRE(mid > 0.20);
    REQUIRE(mid < 0.60);
    a.setTarget({tag(kA, "30%", 0.30)});   // the engine changed its mind mid-count
    CHECK(a.shown()[0].winrate == doctest::Approx(mid));
    settle(a);
    CHECK(a.shown()[0].label == "30%");
}

TEST_CASE("UI-29 animator: a dropped mark is gone at once, without a fade-out") {
    SearchOverlayAnimator a;
    a.setTarget({tag(kA, "28%", 0.28, /*best=*/true), tag(kB, "9%", 0.09)});
    a.setTarget({tag(kA, "28%", 0.28, true)});
    REQUIRE(a.shown().size() == 1);
    CHECK(a.shown()[0].pos == kA);
    CHECK_FALSE(a.animating());

    a.setTarget({});
    CHECK(a.shown().empty());
    CHECK_FALSE(a.animating());
}

TEST_CASE("PROTO-09 animator: snap shows the target immediately") {
    SearchOverlayAnimator a;
    a.setTarget({tag(kA, "28%", 0.28), tag(kB, "9%", 0.09)});
    settle(a);
    a.setTarget({tag(kA, "43%", 0.43)});
    a.snap();
    REQUIRE(a.shown().size() == 1);
    CHECK(a.shown()[0].label == "43%");
    CHECK(a.shown()[0].alpha == doctest::Approx(1.0));
    CHECK_FALSE(a.animating());
}

TEST_CASE("PROTO-09 animator: mate and draw labels are shown as is, not counted") {
    SearchOverlayAnimator a;
    a.setTarget({tag(kA, "62%", 0.62)});
    settle(a);
    a.setTarget({tag(kA, "+M7", 1.0)});
    CHECK(a.shown()[0].label == "+M7");
    CHECK(a.shown()[0].winrate == doctest::Approx(1.0));
    a.advance(0.02);
    CHECK(a.shown()[0].label == "+M7");

    Mark lost;
    lost.pos  = kB;
    lost.kind = Mark::Kind::Lost;
    a.setTarget({lost});
    settle(a);
    REQUIRE(a.shown().size() == 1);
    CHECK(a.shown()[0].kind == Mark::Kind::Lost);
    CHECK(a.shown()[0].label.empty());
}
