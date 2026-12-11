#pragma once

// GUI-independent application logic (settings and text parsing). Kept free of
// ImGui so it can be unit-tested; see tests/test_appcore.cpp.

#include <complex>
#include <cstdint>
#include <istream>
#include <map>
#include <string>
#include <vector>

#include "Structs.h"

namespace gui
{
    // -----------------------------------------------------------------------
    // Settings / config file
    // -----------------------------------------------------------------------

    /** Per-user config directory: %APPDATA%/waveviewer, $XDG_CONFIG_HOME/waveviewer
     *  or ~/.config/waveviewer. Created if missing. Falls back to "." */
    std::string ConfigDir();

    /** The user's home directory ($HOME, or %USERPROFILE% on Windows). */
    std::string HomeDir();

    /** key=value pairs of an ini-style stream; [sections] and comments are skipped. */
    std::map<std::string, std::string> ParseIni(std::istream &in);

    /** Expand a leading $VAR (e.g. "$HOME"); $HOME falls back to %USERPROFILE%. */
    std::string ExpandEnv(const std::string &value);

    /** Read settings from filename, creating a default config file if missing. */
    bool LoadSettings(Settings &settings, const std::string &filename);

    /** Store the directory of `path` as the default path in the config file. */
    bool SetSettingsPath(const std::string &path, const std::string &filename);

    /**
     * Set key=value in the config file, keeping every other line. A key that
     * is not there yet is added to [section], which is created if needed.
     */
    bool SetSetting(const std::string &section, const std::string &key, const std::string &value, const std::string &filename);

    // -----------------------------------------------------------------------
    // View range
    // -----------------------------------------------------------------------

    /**
     * Make [start, start+length) a valid view of a signal of `total` samples:
     * 1 <= length <= min(maxLength, total-reserve) and the view ends inside the
     * signal (with `reserve` samples to spare, e.g. the spectrogram window).
     * Never overflows, whatever the inputs (user expressions can be ~2^63).
     */
    void ClampView(int64_t &start, int64_t &length, int64_t total, int64_t maxLength, int64_t reserve = 0);

    /** A plot-axis coordinate as a sample position, saturating instead of overflowing. */
    int64_t AxisToSample(double x);

    // -----------------------------------------------------------------------
    // Text parsing for the processing dialogs
    // -----------------------------------------------------------------------

    /**
     * Parse a take/skip command, e.g. "s4(t7s1)7s4":
     *   tN = take N samples, sN = skip N samples, dN = insert N zeros,
     *   (...)N = repeat the group N times (N defaults to 1; groups may nest).
     * Pattern codes: 0 = skip, 1 = take, 2 = insert.
     * Returns false with a message in `error` on malformed input.
     */
    bool ParseTakeSkipPattern(const std::string &text, std::vector<int> &pattern, std::string &error);

    /** Comma/space separated real numbers, e.g. "0.25, 0.5, 0.25". */
    bool ParseRealList(const std::string &text, std::vector<float> &values, std::string &error);

    /** Comma separated complex numbers: "1+2j, -0.5-1i, 3, 2j". */
    bool ParseComplexList(const std::string &text, std::vector<std::complex<float>> &values, std::string &error);

    /** Comma/space separated integers, e.g. pilot carrier indices "7, 21, 43". */
    bool ParseIntList(const std::string &text, std::vector<int> &values, std::string &error);
}
