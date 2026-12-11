#pragma once

#include <cstdint>
#include <memory>

#include "AbstractSampleSource.h"

namespace gui
{
    /**
     * A strip showing the real part of the whole signal (min/max envelope),
     * with the current view drawn as a grey box. Clicking or dragging in the
     * strip centres the view at the mouse. Returns true if start changed.
     *
     * The envelope is built once per signal and cached; it is shared by all
     * tabs because they all show the same signal.
     */
    bool OverviewStrip(const char *id, const std::shared_ptr<AbstractSampleSource> &src,
                       int64_t &start, int64_t viewLength, int64_t total);

    /** Height the overview strip and the scroll bar under it take, spacing included. */
    float OverviewReservedHeight();

    /** Height left for plots in the current child window above the overview strip and scroll bar. */
    float PlotAreaHeight();

    /** Rebuild the overview on next draw, e.g. after a signal was reconfigured. */
    void InvalidateOverview();
}
