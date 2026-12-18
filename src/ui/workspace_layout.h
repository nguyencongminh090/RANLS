#pragma once

enum class WorkspaceSize { Narrow, Default, Wide };

constexpr WorkspaceSize workspaceSize(int width, int height)
{
    if (width < 1000 || height < 700) return WorkspaceSize::Narrow;
    if (width >= 1440 && height >= 850) return WorkspaceSize::Wide;
    return WorkspaceSize::Default;
}

constexpr double boardFraction(WorkspaceSize size, double preference)
{
    if (preference >= .15 && preference <= .85) return preference;
    if (size == WorkspaceSize::Narrow) return .48;
    return size == WorkspaceSize::Wide ? .52 : .50;
}
