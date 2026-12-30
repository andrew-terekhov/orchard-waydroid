#!/usr/bin/python3 -I
"""labwc-rule.py add|remove RC_XML: full screen for Waydroid windows in labwc.

Edits the text, so comments and formatting stay. `add` keeps a copy in RC_XML.bak-android and
does nothing if there already is a rule for waydroid windows.
"""
import os, re, shutil, sys
import xml.etree.ElementTree as ET

BLOCK = """
  <!-- orchard-waydroid: Android windows open in full screen. Super+F or "Android Fullscreen" toggles it. -->
  <windowRules>
    <windowRule identifier="waydroid*"><action name="ToggleFullscreen" /></windowRule>
  </windowRules>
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
        if re.search(r'identifier="waydroid', text, re.I):
            return
        end = re.search(r"</(labwc|openbox)_config>", text)
        if not end:
            sys.exit(f"{path}: no </labwc_config>")
        shutil.copy2(path, path + ".bak-android")
        write(path, text[:end.start()] + BLOCK.lstrip("\n") + text[end.start():])
    elif BLOCK.lstrip("\n") in text:
        write(path, text.replace(BLOCK.lstrip("\n"), ""))


main()
