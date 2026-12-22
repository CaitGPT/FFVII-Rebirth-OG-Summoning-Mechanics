"""Offline check of the settings page we ship for reLink (package/.../reFramework.json) against the INI it edits, the
settings the mod reads, and the limits in reLink 2.0.3's docs (docs/Registry.md and docs/Declarative.md there).

    python tests/manifest_test.py        (exit code 0 when everything agrees)
"""
import configparser, json, pathlib, re, sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
PAGE = ROOT / "package" / "End" / "Mods" / "OGSummoningMechanics"
failures = []


def check(ok, what):
    if not ok:
        failures.append(what)


text = (PAGE / "reFramework.json").read_text(encoding="utf-8")
page = json.loads(text)
ini = configparser.ConfigParser(comment_prefixes=(";", "#"), inline_comment_prefixes=None, interpolation=None, strict=True)
ini.read_string((PAGE / page["config"]["file"]).read_text(encoding="utf-8"))   # strict: no key or section twice
section = page["config"]["section"]
version = re.search(r'Version = "([^"]+)"', (ROOT / "native" / "src" / "dllmain.cpp").read_text(encoding="utf-8")).group(1)
parser = (ROOT / "native" / "src" / "settings.hpp").read_text(encoding="utf-8")
known = set(re.findall(r'key == "(\w+)"', parser))


def plain(s, limit, what):
    check(0 < len(s) <= limit and "\n" not in s and "<" not in s and not s.startswith("$"), f"{what}: {s!r} ({len(s)} of {limit})")


check(len(text) <= 64 * 1024, "the page is within 64 KiB")
check(re.fullmatch(r"[A-Za-z0-9_-][A-Za-z0-9._-]{0,63}", page["id"]) is not None, "the mod's id")
plain(page["name"], 28, "name")
plain(page["version"], 24, "version")
plain(page["author"], 40, "author")
plain(page["description"], 128, "description")
check(page["version"] == version, f"version {page['version']}, the DLL's {version}")
check(ini.has_section(section), f"section {section}")
seen, keys = {}, set()
for s in page["settings"]:
    i = s["id"]
    check(i not in seen and len(i) <= 40, f"id {i}")
    plain(s["label"], 32, f"{i} label")
    plain(s["help"], 128, f"{i} help")
    check(s.get("apply") == "live", f"{i}: the mod re-reads its file, so it applies live")
    key = s["key"]
    check(key.lower() not in keys, f"{i}: key {key} twice")
    keys.add(key.lower())
    check(key.lower() in known, f"{i}: the mod does not read {key}")
    value, default = ini.get(section, key, fallback=None), s["default"]
    if isinstance(default, bool):
        check(value == ("1" if default else "0"), f"{key}={value}, default {default}")
    elif "choices" in s:
        check(2 <= len(s["choices"]) <= 128 and len(set(s["choices"])) == len(s["choices"]), f"{i} choices")
        for c in s["choices"]:
            plain(c, 24, f"{i} choice")
            word = re.sub(r"[ _-]", "", c).lower()
            check(f'"{word}"' in parser, f"{i}: the mod does not know {c}")
        check(default in s["choices"] and value == default, f"{key}={value}, default {default}")
    else:
        step = s.get("step", 1)
        steps = (s["max"] - s["min"]) / step
        check(steps == int(steps) and 1 <= steps <= 10 and s["min"] <= default <= s["max"], f"{i} range")
        check(value == str(default), f"{key}={value}, default {default}")
    for parent, want in s.get("visibleWhen", {}).items():
        p = seen.get(parent)
        check(p is not None and (want in p["choices"] if "choices" in p else isinstance(want, bool)), f"{i}: visibleWhen {parent}")
    seen[i] = s

print(f"manifest test: {len(page['settings'])} settings, {len(failures)} failed")
for f in failures:
    print("   FAIL", f)
sys.exit(1 if failures else 0)
