// Tests for the GUI-independent application logic in gui/AppCore.*

#include "doctest/doctest.h"

#include "AppCore.h"
#include "TestHelpers.h"

#include <fstream>
#include <sstream>

using namespace gui;

static std::vector<int> Rep(int code, int n) { return std::vector<int>(n, code); }
static std::vector<int> Cat(std::initializer_list<std::vector<int>> parts)
{
    std::vector<int> out;
    for (const auto &p : parts) out.insert(out.end(), p.begin(), p.end());
    return out;
}

TEST_CASE("ParseTakeSkipPattern: simple commands")
{
    std::vector<int> p;
    std::string err;
    REQUIRE(ParseTakeSkipPattern("t3s2", p, err));
    CHECK(p == Cat({Rep(1, 3), Rep(0, 2)}));

    REQUIRE(ParseTakeSkipPattern("t1d2", p, err));
    CHECK(p == Cat({Rep(1, 1), Rep(2, 2)}));

    REQUIRE(ParseTakeSkipPattern(" t 2 s 1 ", p, err)); // whitespace is ignored
    CHECK(p == Cat({Rep(1, 2), Rep(0, 1)}));
}

TEST_CASE("ParseTakeSkipPattern: groups and nesting")
{
    std::vector<int> p;
    std::string err;
    REQUIRE(ParseTakeSkipPattern("s4(t7s1)7s4", p, err));
    std::vector<int> expected = Rep(0, 4);
    for (int i = 0; i < 7; i++) expected = Cat({expected, Rep(1, 7), Rep(0, 1)});
    expected = Cat({expected, Rep(0, 4)});
    CHECK(p == expected);

    REQUIRE(ParseTakeSkipPattern("((t1s1)2d1)3", p, err));
    std::vector<int> inner = Cat({Rep(1, 1), Rep(0, 1), Rep(1, 1), Rep(0, 1), Rep(2, 1)});
    CHECK(p == Cat({inner, inner, inner}));

    REQUIRE(ParseTakeSkipPattern("(t2)", p, err)); // count defaults to 1
    CHECK(p == Rep(1, 2));
    REQUIRE(ParseTakeSkipPattern("ts", p, err));
    CHECK(p == Cat({Rep(1, 1), Rep(0, 1)}));
}

TEST_CASE("ParseTakeSkipPattern: malformed input is rejected, not looped on")
{
    std::vector<int> p;
    std::string err;
    for (std::string bad : {"(t1s1", "t1)", "((t1)2", "x3", "t0", "", "s5", "d5", "t99999999999"}) {
        CAPTURE(bad);
        err.clear();
        CHECK_FALSE(ParseTakeSkipPattern(bad, p, err));
        CHECK_FALSE(err.empty());
    }
    // Enormous expansion is capped
    CHECK_FALSE(ParseTakeSkipPattern("((t1000)1000)1000", p, err));
}

TEST_CASE("ParseRealList")
{
    std::vector<float> v;
    std::string err;
    REQUIRE(ParseRealList("0.25, 0.5 ,0.25", v, err));
    CHECK(v == std::vector<float>{0.25f, 0.5f, 0.25f});
    REQUIRE(ParseRealList("1e-3 -2", v, err));
    CHECK(v == std::vector<float>{1e-3f, -2.0f});
    CHECK_FALSE(ParseRealList("1, abc", v, err));
    CHECK_FALSE(ParseRealList("1.0x", v, err));
    CHECK_FALSE(ParseRealList("  ", v, err));
}

TEST_CASE("ParseComplexList")
{
    std::vector<std::complex<float>> v;
    std::string err;
    REQUIRE(ParseComplexList("1+2j, -0.5-1i, 3, 2j, -j", v, err));
    REQUIRE(v.size() == 5);
    CHECK(v[0] == std::complex<float>(1, 2));
    CHECK(v[1] == std::complex<float>(-0.5f, -1));
    CHECK(v[2] == std::complex<float>(3, 0));
    CHECK(v[3] == std::complex<float>(0, 2));
    CHECK(v[4] == std::complex<float>(0, -1));
    CHECK_FALSE(ParseComplexList("1+2k", v, err));
    CHECK_FALSE(ParseComplexList("", v, err));
}

TEST_CASE("ParseIntList")
{
    std::vector<int> v;
    std::string err;
    REQUIRE(ParseIntList("7, 21 43", v, err));
    CHECK(v == std::vector<int>{7, 21, 43});
    CHECK_FALSE(ParseIntList("7, 2.5", v, err));
    CHECK_FALSE(ParseIntList("seven", v, err));
}

TEST_CASE("ParseIni skips sections, comments and blank lines, handles CRLF")
{
    std::istringstream in("[Directory settings]\r\n; comment\r\n# other\r\n\r\npath = /data/iq \r\nupdatePath=True\r\n");
    auto m = ParseIni(in);
    CHECK(m.size() == 2);
    CHECK(m["path"] == "/data/iq");
    CHECK(m["updatePath"] == "True");
}

TEST_CASE("ExpandEnv")
{
    CHECK(ExpandEnv("/plain/path") == "/plain/path");
    CHECK(ExpandEnv("") == "");
    CHECK(ExpandEnv("$HOME") == HomeDir());
    CHECK(ExpandEnv("$HOME/captures") == HomeDir() + "/captures");
    CHECK_FALSE(HomeDir().empty());
}

TEST_CASE("LoadSettings creates a default file, SetSettingsPath updates it")
{
    TempFile ini("settings.ini");
    Settings s;
    s.defaultPath = "unset";
    REQUIRE(LoadSettings(s, ini.str()));
    CHECK(std::filesystem::exists(ini.path));
    CHECK(s.defaultPath == HomeDir());
    CHECK_FALSE(s.updatePath);

    const auto file = (std::filesystem::path("some") / "dir" / "capture.cf32").string();
    REQUIRE(SetSettingsPath(file, ini.str()));
    Settings s2;
    REQUIRE(LoadSettings(s2, ini.str()));
    CHECK(s2.defaultPath == (std::filesystem::path("some") / "dir").string());
    CHECK_FALSE(s2.updatePath); // other keys survive

    // A long ini line must not be truncated (old pubsetbuf code)
    const std::string longDir(600, 'a');
    REQUIRE(SetSettingsPath(longDir + "/x.bin", ini.str()));
    Settings s3;
    REQUIRE(LoadSettings(s3, ini.str()));
    CHECK(s3.defaultPath == longDir);
}

TEST_CASE("SetSetting stores the spectrogram colormap and keeps other keys")
{
    TempFile ini("colormap.ini");
    Settings s;
    REQUIRE(LoadSettings(s, ini.str()));
    CHECK(s.spectrogramColormap == "Viridis");

    REQUIRE(SetSetting("Spectrogram", "colormap", "Plasma", ini.str()));
    REQUIRE(SetSettingsPath((std::filesystem::path("d") / "f.cf32").string(), ini.str()));
    Settings s2;
    REQUIRE(LoadSettings(s2, ini.str()));
    CHECK(s2.spectrogramColormap == "Plasma");
    CHECK(s2.defaultPath == "d");

    // An older ini without the section gets it appended
    TempFile old("old.ini");
    old.Write({'[', 'D', ']', '\n', 'p', 'a', 't', 'h', '=', 'x', '\n'});
    REQUIRE(SetSetting("Spectrogram", "colormap", "Jet", old.str()));
    std::ifstream in(old.path);
    std::string all((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    CHECK(all == "[D]\npath=x\n\n[Spectrogram]\ncolormap=Jet\n");
}

TEST_CASE("ClampView keeps any requested view valid without overflow")
{
    const int64_t big = INT64_MAX;
    const int64_t maxLen = int64_t(1) << 26;
    int64_t start, len;

    start = 0; len = big; // "samples per row" typed as a huge number
    ClampView(start, len, 1000000, maxLen);
    CHECK(start == 0);
    CHECK(len == 1000000);

    start = 5; len = big;
    ClampView(start, len, int64_t(3000000000), maxLen); // larger file: capped at maxLen
    CHECK(len == maxLen);
    CHECK(start == 5);

    start = big; len = 1000; // start beyond the end, sum would overflow
    ClampView(start, len, 1000000, maxLen);
    CHECK(start == 1000000 - 1000);

    start = -big; len = -7;
    ClampView(start, len, 1000000, maxLen);
    CHECK(start == 0);
    CHECK(len == 1);

    start = 0; len = big; // spectrogram reserves its window at the end
    ClampView(start, len, 1000, maxLen, 256);
    CHECK(len == 744);
    CHECK(start == 0);

    start = 3; len = 10; // file shorter than the reserve, or empty
    ClampView(start, len, 100, maxLen, 256);
    CHECK(len == 1);
    CHECK(start == 0);
    ClampView(start, len, 0, maxLen);
    CHECK(len == 1);
    CHECK(start == 0);
}

TEST_CASE("AxisToSample saturates")
{
    CHECK(AxisToSample(12.7) == 12);
    CHECK(AxisToSample(1e30) == int64_t(4000000000000000000));
    CHECK(AxisToSample(-1e30) == -int64_t(4000000000000000000));
    CHECK(AxisToSample(std::nan("")) == 0);
}
