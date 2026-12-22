// OG Summoning Mechanics: reading OGSummoningMechanics.ini. Plain "Key=Value" lines; sections, case and spaces don't
// matter; ";" or "#" starts a comment. Unknown keys and bad values are ignored and named in the log.
#pragma once

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "logic.hpp"

namespace OGSM
{
    inline std::string Trim(const std::string& s)
    {
        size_t a = 0, b = s.size();
        while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
        while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
        return s.substr(a, b - a);
    }

    inline std::string Lower(std::string s)
    {
        for (char& ch : s) ch = char(std::tolower(static_cast<unsigned char>(ch)));
        return s;
    }

    inline bool ParseBool(const std::string& v, bool& out)
    {
        const std::string l = Lower(v);
        if (l == "1" || l == "true" || l == "yes" || l == "on") { out = true; return true; }
        if (l == "0" || l == "false" || l == "no" || l == "off") { out = false; return true; }
        return false;
    }

    // A word choice, compared without case, spaces, "_" or "-": "At once", "AtOnce" and "at-once" are the same.
    inline std::string Word(const std::string& v)
    {
        std::string l;
        for (char ch : Lower(v))
            if (ch != ' ' && ch != '_' && ch != '-') l += ch;
        return l;
    }

    inline bool ParseNumber(const std::string& v, double lo, double hi, double& out)
    {
        char* end = nullptr;
        const double d = std::strtod(v.c_str(), &end);
        if (v.empty() || !end || *end != 0 || !(d >= lo && d <= hi)) return false;
        out = d;
        return true;
    }

    // Applies the file's values over `s`; `notes` gets " (ignored: ...)" for anything not understood.
    inline void ParseSettings(const std::string& text, Settings& s, std::string& notes)
    {
        size_t at = 0;
        while (at <= text.size()) {
            size_t end = text.find('\n', at);
            if (end == std::string::npos) end = text.size();
            std::string line = text.substr(at, end - at);
            at = end + 1;
            if (const size_t c = line.find_first_of(";#"); c != std::string::npos) line.resize(c);
            line = Trim(line);
            if (line.empty() || line[0] == '[') continue;
            const size_t eq = line.find('=');
            if (eq == std::string::npos) { notes += " (ignored: " + line + ")"; continue; }
            const std::string key = Lower(Trim(line.substr(0, eq)));
            const std::string value = Trim(line.substr(eq + 1));
            bool ok = true;
            double d = 0;
            if (key == "summongauge") {
                const std::string l = Word(value);
                if (l == "normal") s.gauge = Gauge::Normal;
                else if (l == "faster") s.gauge = Gauge::Faster;
                else if (l == "atonce") s.gauge = Gauge::AtOnce;
                else ok = false;
            }
            else if (key == "fastermultiplier") { ok = ParseNumber(value, 1, 100, d); if (ok) s.faster = float(d); }
            else if (key == "nostagger") ok = ParseBool(value, s.noStagger);
            else if (key == "severalsummons") ok = ParseBool(value, s.several);
            else if (key == "summonfreely") ok = ParseBool(value, s.freely);
            else if (key == "summonsinanyslot") ok = ParseBool(value, s.anySlot);
            else if (key == "mpcost") {
                const std::string l = Word(value);
                bool on = false;
                if (l == "1997costs" || l == "1997" || l == "original") s.mpCost = MpCost::Original;
                else if ((ok = ParseBool(value, on)) == true) s.mpCost = on ? MpCost::On : MpCost::Off;
            }
            else if (key == "dismisscommand") ok = ParseBool(value, s.dismiss);
            else if (key == "attackpace") {
                const std::string l = Word(value);
                if (l == "normal") s.pace = Pace::Normal;
                else if (l == "fast") s.pace = Pace::Fast;
                else if (l == "fastest") s.pace = Pace::Fastest;
                else ok = false;
            }
            else if (key == "breakdamagelimit") ok = ParseBool(value, s.breakLimit);
            else if (key == "enabled") ok = ParseBool(value, s.enabled);
            else if (key == "afterultimate") {
                const std::string l = Lower(value);
                if (l == "stay") s.stay = true;
                else if (l == "leave") s.stay = false;
                else ok = false;
            }
            else if (key == "maxwaitseconds") { ok = ParseNumber(value, 0, 120, d); if (ok) s.maxWait = float(d); }
            else if (key == "restorebehavior") { ok = ParseNumber(value, 0, 9, d) && d == int(d); if (ok) s.restoreBehavior = uint8_t(d); }
            else if (key == "restoreshow") ok = ParseBool(value, s.restoreShow);
            else if (key == "restoreplace") ok = ParseBool(value, s.restorePlace);
            else if (key == "restorebar") ok = ParseBool(value, s.restoreBar);
            else if (key == "trace") ok = ParseBool(value, s.trace);
            else if (key == "log") ok = ParseBool(value, s.log);
            else ok = false;
            if (!ok) notes += " (ignored: " + line + ")";
        }
    }

    inline std::string Describe(const Settings& s)
    {
        char b[500];
        std::snprintf(b, sizeof(b), "SummonsInAnySlot=%d SummonFreely=%d SummonGauge=%s FasterMultiplier=%g NoStagger=%d SeveralSummons=%d MPCost=%s "
                                    "Enabled=%d AfterUltimate=%s MaxWaitSeconds=%.1f DismissCommand=%d AttackPace=%s "
                                    "BreakDamageLimit=%d RestoreBehavior=%u RestoreShow=%d RestorePlace=%d RestoreBar=%d "
                                    "Trace=%d Log=%d",
                      s.anySlot, s.freely, GaugeName(s.gauge), s.faster, s.noStagger, s.several, MpCostName(s.mpCost), s.enabled,
                      s.stay ? "Stay" : "Leave", s.maxWait, s.dismiss, PaceName(s.pace), s.breakLimit,
                      s.restoreBehavior, s.restoreShow, s.restorePlace, s.restoreBar, s.trace, s.log);
        return b;
    }
}
