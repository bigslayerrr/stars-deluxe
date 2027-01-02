#!/usr/bin/env python3
"""A text never names a button by its letter. With Xbox signs the bar under it says B where the game says A, and somebody who
follows the text goes back. So: a place for the key in the text, {a} {b} {x} {y}, and UI::Theme::KeyText around it.

The ids below are right as they are: their letters go through FormatPromptText, or they aren't about a button to press."""
import json
import os
import re
import sys

LANG = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "lang")
SOURCES = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Sources")
FINE = {"battle.help.a_nick", "battle.help.b_no_nick", "battle.help.below_keys", "battle.help.dpad", "battle.help.up_down",
        "battle.help.up_down_back", "battle.hint.card_keys", "battle.power.z_back", "kb.full",
        "settings.help.button_mode", "settings.value.l_is_a"}        # the game's own setting L=A: its name for the two
KEY = re.compile(r"\{[abxy]\}")
# B, X, Y alone, and A where it can't be the word "a" at the start of a sentence. "X menu" is a name.
LETTER = re.compile(r"(?<![\w{&])(?:[BXY](?![\w}])|(?<=[a-z,+/=] )A(?![\w}])|A(?=[:,]))")


def letters(text):
    return LETTER.findall(re.sub(r"\bX menu\b", "", text))


def bad(english, others):
    out = []
    for key, entry in english.items():
        if key not in FINE and letters(entry["text"]):
            out.append("%s names a button by its letter: %r" % (key, entry["text"]))
    for name, table in others.items():
        for key, entry in table.items():
            if key in english and sorted(set(KEY.findall(entry["text"]))) != sorted(set(KEY.findall(english[key]["text"]))):
                out.append("%s %s: other keys than the English text: %r" % (name, key, entry["text"]))
    return out


def unfilled(english, source):
    """Texts with a key's place whose TR() isn't inside KeyText(...): the player would read "{a}"."""
    out = []
    for key, entry in english.items():
        if KEY.search(entry["text"]) and not key.startswith(("stars.", "options.desc.")):     # those go through one KeyText where they're drawn
            if not re.search(r'KeyText\(TR\("%s"' % re.escape(key), source):
                out.append("%s: no KeyText around it" % key)
    return out


def main():
    english = json.load(open(os.path.join(LANG, "en.json"), encoding="utf-8"))
    others = {f: json.load(open(os.path.join(LANG, f), encoding="utf-8")) for f in sorted(os.listdir(LANG))
              if f.endswith(".json") and f != "en.json"}
    source = ""
    for folder, _, files in os.walk(SOURCES):
        source += "".join(open(os.path.join(folder, f), encoding="latin-1").read() for f in sorted(files) if f.endswith(".cpp"))
    fails = bad(english, others) + unfilled(english, source)
    if "entry->Note() = OneScreen::UI::Theme::KeyText(text)" not in source or "KeyText(ExtraDescription(" not in source:
        fails.append("the Stars menu's or the Options page's descriptions don't go through KeyText")
    # The test itself: each of these has to be found, the others not.
    for text, want in (("press A to go on", 1), ("Hold B to stop", 1), ("One press of Y skips", 1), ("A: choose", 1), ("Choose: D-pad, A", 1),
                       ("A Pok\u00e9mon from your party", 0), ("The size of the X menu.", 0), ("press {a} to go on", 0), ("Bag", 0)):
        if bool(letters(text)) != bool(want):
            fails.append("the test reads %r wrong" % text)
    if not bad({"a.b": {"text": "press {a}"}}, {"xx": {"a.b": {"text": "appuyez sur A"}}}):
        fails.append("the test misses a translation without the key's place")
    print("\n".join("FAIL " + f for f in fails) or "button_words_test: %d texts, %d languages: ok" % (len(english), len(others)))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
