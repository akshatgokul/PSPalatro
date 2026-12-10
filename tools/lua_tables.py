"""Tiny reader for the Lua table literals in the extracted Balatro source.

Handles numbers, strings, names/calls (kept as ('expr', text)), nested tables.
Array items land in d['_arr']. Used only by the data audit.
"""
import re

_NUM = re.compile(r"-?\d+(\.\d+)?([eE][-+]?\d+)?")
_NAME = re.compile(r"[A-Za-z_][\w.]*(\([^()]*\))?")
_KEY = re.compile(r"([A-Za-z_]\w*)\s*=(?!=)")
_KEY_STR = re.compile(r"\[\s*(['\"])([^'\"]*)\1\s*\]\s*=")
_KEY_NUM = re.compile(r"\[\s*(\d+)\s*\]\s*=")


class LuaParser:
    def __init__(self, text):
        self.s = text
        self.i = 0

    def ws(self):
        s = self.s
        while self.i < len(s):
            c = s[self.i]
            if c in " \t\r\n":
                self.i += 1
            elif s.startswith("--[[", self.i):
                self.i = s.find("]]", self.i) + 2
            elif s.startswith("--", self.i):
                j = s.find("\n", self.i)
                self.i = len(s) if j < 0 else j
            else:
                break

    def value(self):
        self.ws()
        s = self.s
        c = s[self.i]
        if c == "{":
            return self.table()
        if c in "\"'":
            return self.string()
        if s.startswith("[[", self.i):
            j = s.find("]]", self.i)
            v = s[self.i + 2:j]
            self.i = j + 2
            return v
        m = _NUM.match(s, self.i)
        if m and not re.match(r"[A-Za-z_]", s[m.end():m.end() + 1] or " "):
            self.i = m.end()
            t = m.group(0)
            v = float(t) if ("." in t or "e" in t.lower()) else int(t)
            op = re.compile(r"\s*([/*])\s*(-?\d+(?:\.\d+)?)").match(s, self.i)
            while op:                       # e.g. extra = 1/4
                v = v / float(op.group(2)) if op.group(1) == "/" else v * float(op.group(2))
                self.i = op.end()
                op = re.compile(r"\s*([/*])\s*(-?\d+(?:\.\d+)?)").match(s, self.i)
            return v
        m = _NAME.match(s, self.i)
        if m:
            self.i = m.end()
            t = m.group(0)
            return {"true": True, "false": False, "nil": None}.get(t, ("expr", t))
        raise ValueError("bad lua at %d: %r" % (self.i, s[self.i:self.i + 40]))

    def string(self):
        s = self.s
        q = s[self.i]
        self.i += 1
        out = []
        while s[self.i] != q:
            if s[self.i] == chr(92):
                self.i += 1
            out.append(s[self.i])
            self.i += 1
        self.i += 1
        return "".join(out)

    def table(self):
        self.i += 1
        d, arr = {}, []
        while True:
            self.ws()
            if self.s[self.i] == "}":
                self.i += 1
                break
            m, m2, m3 = _KEY.match(self.s, self.i), _KEY_STR.match(self.s, self.i), _KEY_NUM.match(self.s, self.i)
            if m:
                self.i = m.end()
                d[m.group(1)] = self.value()
            elif m2:
                self.i = m2.end()
                d[m2.group(2)] = self.value()
            elif m3:
                self.i = m3.end()
                d[int(m3.group(1))] = self.value()
            else:
                arr.append(self.value())
            self.ws()
            if self.s[self.i] in ",;":
                self.i += 1
        if arr:
            d["_arr"] = arr
        return d


def find_table(text, start_pattern):
    """Return the parsed table whose opening brace ends the first match of start_pattern."""
    m = re.search(start_pattern, text)
    i = m.end() - 1
    assert text[i] == "{", start_pattern
    depth, j, in_str = 0, i, None
    while True:
        c = text[j]
        if in_str:
            if c == chr(92):
                j += 1
            elif c == in_str:
                in_str = None
        elif c in "\"'":
            in_str = c
        elif text.startswith("--", j):
            j = text.index("\n", j)
            continue
        elif c == "{":
            depth += 1
        elif c == "}":
            depth -= 1
            if depth == 0:
                break
        j += 1
    return LuaParser(text[i:j + 1]).value()
