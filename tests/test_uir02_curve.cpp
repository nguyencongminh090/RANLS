#include "vendor/doctest.h"
#include "ui/motion_curve.h"

TEST_CASE("UIR-02: cubic reversal starts at visual progress and skips duplicate requests")
{
    motion::Curve fade;
    fade.to(1, motion::noticeOpen);
    REQUIRE(fade.advance(0.075));
    CHECK(fade.value() == doctest::Approx(0.875));
    fade.to(0, motion::noticeClose);
    CHECK(fade.value() == doctest::Approx(0.875));
    REQUIRE(fade.advance(0.060));
    CHECK(fade.value() == doctest::Approx(0.875 * 0.875));
    fade.to(0, motion::noticeClose);
    CHECK_FALSE(fade.advance(0.060));
    CHECK(fade.value() == 0);
}

TEST_CASE("UIR-02: repeated emphasis coalesces, snaps and can restart")
{
    motion::Curve cue;
    cue.pulse(motion::bestMove);
    CHECK(cue.advance(0.080));
    cue.pulse(motion::bestMove);
    CHECK(cue.value() == doctest::Approx(0.125));
    CHECK_FALSE(cue.advance(0.080));
    cue.pulse(motion::selection);
    CHECK(cue.value() == 1);
    cue.snap();
    CHECK_FALSE(cue.active());
    CHECK(cue.value() == 0);
}

TEST_CASE("UIR-02: workspace timing catalogue uses cubic entry and exit")
{
    auto check = [](motion::Timing timing, int ms, double midpoint) {
        motion::Curve curve;
        curve.to(1, timing);
        REQUIRE(curve.advance(ms / 2000.0));
        CHECK(curve.value() == doctest::Approx(midpoint));
        CHECK_FALSE(curve.advance(ms / 2000.0));
        CHECK(curve.value() == 1);
    };
    check(motion::panelOpen, 180, 0.875);
    check(motion::panelClose, 150, 0.125);
    check(motion::pageChange, 150, 0.875);
    check(motion::engineState, 120, 0.875);
    check(motion::bestMove, 160, 0.875);
    check(motion::graphSample, 150, 0.875);
    check(motion::selection, 120, 0.875);
    check(motion::noticeOpen, 150, 0.875);
    check(motion::noticeClose, 120, 0.125);
}
