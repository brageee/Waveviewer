#include <algorithm>
#include "AppCore.h"

#include <cctype>
#include <cerrno>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>

namespace fs = std::filesystem;

namespace gui
{
    namespace
    {
        std::string GetEnv(const char *name)
        {
            const char *v = std::getenv(name);
            return v ? std::string(v) : std::string();
        }

        std::string Trim(const std::string &s)
        {
            size_t a = 0, b = s.size();
            while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) a++;
            while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) b--;
            return s.substr(a, b - a);
        }

        std::vector<std::string> DefaultConfigLines()
        {
            return {"[Directory settings]", "path=$HOME", "updatePath=False", "", "[Spectrogram]", "colormap=Viridis"};
        }

        bool WriteLines(const std::string &filename, const std::vector<std::string> &lines)
        {
            std::ofstream file(filename, std::ios::out | std::ios::trunc);
            if (!file)
                return false;
            for (const auto &l : lines)
                file << l << '\n';
            return static_cast<bool>(file);
        }

        // Maximum number of pattern entries: protects against e.g. "(t1)999999999".
        constexpr size_t kMaxPattern = 10000000;

        class TakeSkipParser
        {
        public:
            explicit TakeSkipParser(const std::string &t) : text(t) {}

            bool Parse(std::vector<int> &out, std::string &error)
            {
                out.clear();
                if (!Sequence(out, 0, error))
                    return false;
                if (pos != text.size()) {
                    error = "Unexpected ')' at position " + std::to_string(pos + 1);
                    return false;
                }
                return true;
            }

        private:
            void SkipSpace() { while (pos < text.size() && std::isspace(static_cast<unsigned char>(text[pos]))) pos++; }

            // Optional count; `fallback` when absent.
            bool Count(long long &n, long long fallback, std::string &error)
            {
                SkipSpace();
                if (pos >= text.size() || !std::isdigit(static_cast<unsigned char>(text[pos]))) {
                    n = fallback;
                    return true;
                }
                n = 0;
                while (pos < text.size() && std::isdigit(static_cast<unsigned char>(text[pos]))) {
                    n = n * 10 + (text[pos] - '0');
                    if (n > static_cast<long long>(kMaxPattern)) {
                        error = "Count too large";
                        return false;
                    }
                    pos++;
                }
                return true;
            }

            bool Append(std::vector<int> &out, const std::vector<int> &item, long long times, std::string &error)
            {
                if (times < 1) {
                    error = "Counts must be at least 1";
                    return false;
                }
                if (item.size() * static_cast<size_t>(times) + out.size() > kMaxPattern) {
                    error = "Pattern is too long";
                    return false;
                }
                for (long long k = 0; k < times; k++)
                    out.insert(out.end(), item.begin(), item.end());
                return true;
            }

            bool Sequence(std::vector<int> &out, int depth, std::string &error)
            {
                while (true) {
                    SkipSpace();
                    if (pos >= text.size() || text[pos] == ')')
                        return true;
                    const char c = static_cast<char>(std::tolower(static_cast<unsigned char>(text[pos])));
                    if (c == 't' || c == 's' || c == 'd') {
                        pos++;
                        long long n;
                        if (!Count(n, 1, error))
                            return false;
                        const int code = (c == 't') ? 1 : (c == 's') ? 0 : 2;
                        if (!Append(out, {code}, n, error))
                            return false;
                    } else if (c == '(') {
                        if (depth > 32) {
                            error = "Groups nested too deeply";
                            return false;
                        }
                        const size_t open = pos++;
                        std::vector<int> group;
                        if (!Sequence(group, depth + 1, error))
                            return false;
                        if (pos >= text.size() || text[pos] != ')') {
                            error = "Missing ')' for '(' at position " + std::to_string(open + 1);
                            return false;
                        }
                        pos++;
                        long long n;
                        if (!Count(n, 1, error) || !Append(out, group, n, error))
                            return false;
                    } else {
                        error = std::string("Unexpected '") + text[pos] + "' at position " + std::to_string(pos + 1) +
                                " (use t, s, d and parentheses)";
                        return false;
                    }
                }
            }

            const std::string &text;
            size_t pos = 0;
        };

        // Split on commas, semicolons and whitespace; empty tokens are skipped.
        std::vector<std::string> Tokens(const std::string &text, bool splitOnSpace)
        {
            std::vector<std::string> out;
            std::string cur;
            for (char c : text) {
                const bool sep = c == ',' || c == ';' || (splitOnSpace && std::isspace(static_cast<unsigned char>(c)));
                if (sep) {
                    if (!Trim(cur).empty()) out.push_back(Trim(cur));
                    cur.clear();
                } else {
                    cur += c;
                }
            }
            if (!Trim(cur).empty()) out.push_back(Trim(cur));
            return out;
        }

        bool ParseFloat(const std::string &s, float &v)
        {
            if (s.empty()) return false;
            errno = 0;
            char *end = nullptr;
            v = std::strtof(s.c_str(), &end);
            return errno == 0 && end == s.c_str() + s.size();
        }
    } // namespace

    // ---------------------------------------------------------------------------
    std::string HomeDir()
    {
        std::string home = GetEnv("HOME");
#ifdef _WIN32
        if (home.empty()) home = GetEnv("USERPROFILE");
#endif
        return home;
    }

    std::string ConfigDir()
    {
        fs::path dir;
#ifdef _WIN32
        const std::string appData = GetEnv("APPDATA");
        if (!appData.empty()) dir = fs::path(appData) / "waveviewer";
#else
        const std::string xdg = GetEnv("XDG_CONFIG_HOME");
        if (!xdg.empty()) dir = fs::path(xdg) / "waveviewer";
        else if (!HomeDir().empty()) dir = fs::path(HomeDir()) / ".config" / "waveviewer";
#endif
        if (dir.empty())
            return ".";
        std::error_code ec;
        fs::create_directories(dir, ec);
        return ec ? std::string(".") : dir.string();
    }

    std::map<std::string, std::string> ParseIni(std::istream &in)
    {
        std::map<std::string, std::string> result;
        std::string line;
        while (std::getline(in, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            const std::string t = Trim(line);
            if (t.empty() || t[0] == '[' || t[0] == '#' || t[0] == ';')
                continue;
            const size_t eq = t.find('=');
            if (eq == std::string::npos)
                continue;
            result[Trim(t.substr(0, eq))] = Trim(t.substr(eq + 1));
        }
        return result;
    }

    std::string ExpandEnv(const std::string &value)
    {
        if (value.empty() || value[0] != '$')
            return value;
        // "$HOME/captures": the variable name ends at the first path separator
        const size_t sep = value.find_first_of("/\\", 1);
        const std::string name = value.substr(1, sep == std::string::npos ? std::string::npos : sep - 1);
        const std::string rest = sep == std::string::npos ? std::string() : value.substr(sep);
        if (name == "HOME")
            return HomeDir() + rest;
        return GetEnv(name.c_str()) + rest;
    }

    bool LoadSettings(Settings &settings, const std::string &filename)
    {
        std::map<std::string, std::string> values;
        std::ifstream file(filename);
        if (file) {
            values = ParseIni(file);
        } else {
            const auto lines = DefaultConfigLines();
            if (!WriteLines(filename, lines))
                std::cerr << "Could not create config file " << filename << std::endl;
            std::istringstream defaults("path=$HOME\nupdatePath=False\n");
            values = ParseIni(defaults);
        }
        if (values.count("path"))
            settings.defaultPath = ExpandEnv(values["path"]);
        if (values.count("updatePath")) {
            std::string v = values["updatePath"];
            for (auto &c : v) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            settings.updatePath = (v == "true" || v == "1");
        }
        if (values.count("colormap") && !values["colormap"].empty())
            settings.spectrogramColormap = values["colormap"];
        return true;
    }

    bool SetSetting(const std::string &section, const std::string &key, const std::string &value, const std::string &filename)
    {
        std::vector<std::string> lines;
        {
            std::ifstream file(filename);
            if (!file) {
                lines = DefaultConfigLines();
            } else {
                std::string line;
                while (std::getline(file, line)) {
                    if (!line.empty() && line.back() == '\r') line.pop_back();
                    lines.push_back(line);
                }
            }
        }
        const std::string header = "[" + section + "]";
        size_t insertAt = std::string::npos; // after the last line of [section]
        bool inSection = false;
        for (size_t i = 0; i < lines.size(); i++) {
            const std::string t = Trim(lines[i]);
            if (!t.empty() && t[0] == '[') {
                inSection = (t == header);
                if (inSection) insertAt = i + 1;
                continue;
            }
            const size_t eq = t.find('=');
            if (eq != std::string::npos && t[0] != '#' && t[0] != ';' && Trim(t.substr(0, eq)) == key) {
                lines[i] = key + "=" + value;
                return WriteLines(filename, lines);
            }
            if (inSection && !t.empty()) insertAt = i + 1;
        }
        if (insertAt == std::string::npos) {
            if (!lines.empty() && !Trim(lines.back()).empty()) lines.push_back("");
            lines.push_back(header);
            insertAt = lines.size();
        }
        lines.insert(lines.begin() + static_cast<std::ptrdiff_t>(insertAt), key + "=" + value);
        return WriteLines(filename, lines);
    }

    bool SetSettingsPath(const std::string &path, const std::string &filename)
    {
        return SetSetting("Directory settings", "path", fs::path(path).parent_path().string(), filename);
    }

    // ---------------------------------------------------------------------------
    void ClampView(int64_t &start, int64_t &length, int64_t total, int64_t maxLength, int64_t reserve)
    {
        const int64_t usable = std::max<int64_t>(total - std::max<int64_t>(reserve, 0), 1);
        length = std::clamp<int64_t>(length, 1, std::max<int64_t>(std::min(maxLength, usable), 1));
        start = std::clamp<int64_t>(start, 0, std::max<int64_t>(usable - length, 0));
    }

    int64_t AxisToSample(double x)
    {
        constexpr double limit = 4.0e18; // well inside int64_t, and sums of two stay inside too
        if (!(x == x)) // NaN
            return 0;
        return static_cast<int64_t>(std::clamp(x, -limit, limit));
    }

    // ---------------------------------------------------------------------------
    bool ParseTakeSkipPattern(const std::string &text, std::vector<int> &pattern, std::string &error)
    {
        TakeSkipParser parser(text);
        if (!parser.Parse(pattern, error))
            return false;
        int consumed = 0, produced = 0;
        for (int p : pattern) {
            if (p != 2) consumed = 1;
            if (p != 0) produced = 1;
        }
        if (!consumed || !produced) {
            error = "Pattern must read at least one input sample (t or s) and output at least one sample (t or d)";
            return false;
        }
        return true;
    }

    bool ParseRealList(const std::string &text, std::vector<float> &values, std::string &error)
    {
        values.clear();
        for (const auto &tok : Tokens(text, true)) {
            float v;
            if (!ParseFloat(tok, v)) {
                error = "Not a number: '" + tok + "'";
                return false;
            }
            values.push_back(v);
        }
        if (values.empty()) {
            error = "No values given";
            return false;
        }
        return true;
    }

    bool ParseComplexList(const std::string &text, std::vector<std::complex<float>> &values, std::string &error)
    {
        values.clear();
        for (std::string tok : Tokens(text, false)) {
            std::string s;
            for (char c : tok)
                if (!std::isspace(static_cast<unsigned char>(c))) s += c;
            float re = 0.0f, im = 0.0f;
            bool ok = false;
            const char last = s.empty() ? '\0' : static_cast<char>(std::tolower(static_cast<unsigned char>(s.back())));
            if (last == 'i' || last == 'j') {
                s.pop_back();
                // Split at the last +/- that is not an exponent sign or the leading sign.
                size_t split = std::string::npos;
                for (size_t k = s.size(); k-- > 1;) {
                    if ((s[k] == '+' || s[k] == '-') && std::tolower(static_cast<unsigned char>(s[k - 1])) != 'e') {
                        split = k;
                        break;
                    }
                }
                if (split == std::string::npos) {
                    std::string imag = s;
                    if (imag.empty() || imag == "+" || imag == "-") imag += "1";
                    ok = ParseFloat(imag, im);
                } else {
                    std::string imag = s.substr(split);
                    if (imag == "+" || imag == "-") imag += "1";
                    ok = ParseFloat(s.substr(0, split), re) && ParseFloat(imag, im);
                }
            } else {
                ok = ParseFloat(s, re);
            }
            if (!ok) {
                error = "Not a complex number: '" + tok + "' (use e.g. 1+2j)";
                return false;
            }
            values.emplace_back(re, im);
        }
        if (values.empty()) {
            error = "No values given";
            return false;
        }
        return true;
    }

    bool ParseIntList(const std::string &text, std::vector<int> &values, std::string &error)
    {
        values.clear();
        for (const auto &tok : Tokens(text, true)) {
            errno = 0;
            char *end = nullptr;
            const long v = std::strtol(tok.c_str(), &end, 10);
            if (errno != 0 || end != tok.c_str() + tok.size()) {
                error = "Not an integer: '" + tok + "'";
                return false;
            }
            values.push_back(static_cast<int>(v));
        }
        return true;
    }
}
