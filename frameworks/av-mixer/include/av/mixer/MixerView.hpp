#pragma once

#include "av/mixer/Mixer.hpp"
#include "av/ui/Ui.hpp"

#include <string>
#include <vector>

// Mixer window built from av-ui widgets. The widgets are owned by the Ui tree; this class keeps
// non-owning pointers to them. Use it on the UI thread only.
//
// Fader: slider 0..1 maps to gain with fader_to_gain(), so unity gain sits at about 0.707.
// Pan: slider 0..1 maps to pan -1..1.

namespace av::mixer {

// Fader position to linear gain: gain = 2 * position^2, range 0..2.
[[nodiscard]] float fader_to_gain(float position) noexcept;
[[nodiscard]] float gain_to_fader(float gain) noexcept;

class MixerView {
public:
    // Adds one column per strip and a master column to ui.root(). `names` gives the strip labels;
    // missing names are shown as "Strip N". The mixer must outlive the view.
    MixerView(av::ui::Ui& ui, Mixer& mixer, const std::vector<std::string>& names);

    // Copies the current meter peaks from the mixer into the meter widgets.
    void sync_meters();

    // Re-reads every parameter from the mixer (for example after changes made elsewhere).
    void sync_controls();

private:
    struct Column {
        av::ui::Slider* fader = nullptr;
        av::ui::Slider* pan = nullptr; // null for the master column
        av::ui::Toggle* mute = nullptr;
        av::ui::Toggle* solo = nullptr; // null for the master column
        av::ui::Meter* meter = nullptr;
    };

    Mixer& mixer_;
    std::vector<Column> strips_;
    Column master_{};
};

} // namespace av::mixer
