#pragma once

#include "av/ui/Widget.hpp"

namespace av::ui {

// Stacks the visible children of `parent` top to bottom inside its bounds. Each child takes the
// full inner width and its preferred height. Call this again after the parent's bounds change.
void layout_column(Widget& parent, float padding, float spacing);

// Places the visible children of `parent` left to right. Each child takes the full inner height and
// its preferred width.
void layout_row(Widget& parent, float padding, float spacing);

} // namespace av::ui
