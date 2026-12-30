#!/usr/bin/python3 -I
"""labwc-rule.py add|remove RC_XML: full screen and navigation buttons for Waydroid windows in labwc.

Edits the text, so comments and formatting stay. `add` keeps a copy in RC_XML.bak-android and
leaves out what is already there.
"""
import os, re, shutil, sys
import xml.etree.ElementTree as ET

RULE = """\
  <!-- orchard-waydroid: Android windows open in full screen. Super+F or "Android Fullscreen" toggles it. -->
  <windowRules>
    <windowRule identifier="waydroid*"><action name="ToggleFullscreen" /></windowRule>
  </windowRules>
"""
KEYS = """\
  <!-- orchard-waydroid: Android's Overview and Home buttons arrive as these keys, which no keyboard has. -->
  <keyboard>
    <keybind key="XF86TaskPane"><action name="ToggleOverview" /></keybind>
    <keybind key="XF86LaunchF"><action name="Execute" command="labwc --home" /></keybind>
  </keyboard>
"""


def write(path, text):
    ET.fromstring(text.encode())  # never leave a broken file
    tmp = path + ".new"
    with open(tmp, "w") as f:
        f.write(text)
    shutil.copymode(path, tmp)
    os.replace(tmp, path)


def main():
    if len(sys.argv) != 3 or sys.argv[1] not in ("add", "remove"):
        sys.exit(__doc__)
    path = os.path.realpath(sys.argv[2])
    text = open(path).read()
    if sys.argv[1] == "add":
        new = "".join(block for block, known in ((RULE, 'identifier="waydroid'), (KEYS, 'key="XF86TaskPane"'))
                      if not re.search(known, text, re.I))
        if not new:
            return
        end = re.search(r"</(labwc|openbox)_config>", text)
        if not end:
            sys.exit(f"{path}: no </labwc_config>")
        if not os.path.exists(path + ".bak-android"):
            shutil.copy2(path, path + ".bak-android")
        write(path, text[:end.start()] + new + text[end.start():])
    elif RULE in text or KEYS in text:
        write(path, text.replace(RULE, "").replace(KEYS, ""))


main()
