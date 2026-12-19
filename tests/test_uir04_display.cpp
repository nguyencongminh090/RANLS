#include "vendor/doctest.h"
#include "ui/analysis_display.h"

TEST_CASE("UIR-04: rank groups preserve holes and the leading reported slot")
{
    std::vector<PVLine> lines(4);
    lines[0].moves = {{7, 7}};
    lines[0].pvIndex = 5;
    lines[2].moves = {{7, 7}};
    lines[3].moves = {{8, 8}};
    auto groups = analysis_display::ranks(lines);
    CHECK(groups.size() == 2);
    CHECK(analysis_display::rankLabel(groups.at({7, 7}), true) == "#3, #5");
    CHECK(analysis_display::rankLabel(groups.at({7, 7}), false) == "#3+1");
    CHECK(analysis_display::rankLabel(groups.at({8, 8}), false) == "#4");
}

TEST_CASE("UIR-04: compact units change only at decimal boundaries")
{
    CHECK(analysis_display::compact(999) == "999");
    CHECK(analysis_display::compact(1000) == "1.0k");
    CHECK(analysis_display::compact(999999) == "999.9k");
    CHECK(analysis_display::compact(1234567) == "1.2M");
    CHECK(analysis_display::compact(12345678901LL) == "12.3G");
}

TEST_CASE("UIR-04: signed mate takes precedence over abbreviated engine text")
{
    CHECK(analysis_display::evaluation(1, 3, "M3") == "+M3 / 100.0%");
    CHECK(analysis_display::evaluation(0, -2, "") == "-M2 / 0.0%");
    CHECK(analysis_display::evaluation(.625, 0, "+8") == "+8 / 62.5%");
}
