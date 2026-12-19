#include "vendor/doctest.h"
#include "ui/workspace_layout.h"

TEST_CASE("UIR-03: either short axis selects narrow, both large axes select wide")
{
    CHECK(workspaceSize(999, 850) == WorkspaceSize::Narrow);
    CHECK(workspaceSize(1440, 699) == WorkspaceSize::Narrow);
    CHECK(workspaceSize(1000, 700) == WorkspaceSize::Default);
    CHECK(workspaceSize(1439, 850) == WorkspaceSize::Default);
    CHECK(workspaceSize(1440, 849) == WorkspaceSize::Default);
    CHECK(workspaceSize(1440, 850) == WorkspaceSize::Wide);
    CHECK(boardFraction(WorkspaceSize::Narrow, 0) == .48);
    CHECK(boardFraction(WorkspaceSize::Default, -1) == .50);
    CHECK(boardFraction(WorkspaceSize::Wide, 1) == .52);
    CHECK(boardFraction(WorkspaceSize::Narrow, .56) == .56);
}
