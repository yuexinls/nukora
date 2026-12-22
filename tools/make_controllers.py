# Copyright (c) 2026 Nukora
# This Source Code Form is subject to the terms of the
# Mozilla Public License, v. 2.0.
# If a copy of the MPL was not distributed with this file,
# You can obtain one at https://mozilla.org/MPL/2.0/.
"""Makes frontend/qt/art/controllers/*.svg, the controllers ControllerView.qml
shows, from TheHoodieGuy02's "8th Gen Console Vector Gamepad Collection" (CC0,
https://opengameart.org/content/8th-gen-console-vector-gamepad-collection):

    tools/make_controllers.py <folder with the unpacked VectorGamepad.zip>

Three pictures of each, all of the same size: the body without its buttons, the
buttons, and the buttons pressed. In Nukora's colours: black, pressed in pink."""
import re
import sys
import xml.etree.ElementTree as ET

NOTE = """<!-- Copyright (c) 2026 Nukora
     This Source Code Form is subject to the terms of the
     Mozilla Public License, v. 2.0.
     If a copy of the MPL was not distributed with this file,
     You can obtain one at https://mozilla.org/MPL/2.0/.
     Made by tools/make_controllers.py from "8th Gen Console Vector Gamepad Collection" by TheHoodieGuy02 (CC0),
     https://opengameart.org/content/8th-gen-console-vector-gamepad-collection -->
"""
PADS = {
    "xbox": ("Xbox One.svg", (285, 525, 1485, 1115),
             {"Right_x0020_Shoulder", "Left_x0020_Shoulder", "Right_x0020_Stick", "Left_x0020_Stick", "D-pad", "Windows",
              "Menu", "A", "B", "X", "Y"}),
    "playstation": ("Dualshock 4.svg", (170, 480, 1708, 1090),
                    {"Right_x0020_Shoulder", "Left_x0020_Shoulder", "Right_x0020_Stick", "Left_x0020_Stick",
                     "D-pad_x0020_Left", "D-pad_x0020_Right", "D-pad_x0020_Up", "D-pad_x0020_Down", "Triangle", "Square",
                     "Cross", "Circle", "Options", "Share"}),
}
# The originals' colours, and ours.
UP = {"#4D4D4D": "#1E1E21", "#333333": "#131315", "#1A1A1A": "#2B2B30", "black": "#0A0A0C", "white": "#A5A5AE",
      "#6699FF": "#6699FF", "#CCCCCC": "#8A8A92"}
BODY_LINE = "#5A5A63"
PRESSED = {"#1A1A1A": "#D87991", "black": "#D87991", "white": "#FCA1B8", "none": "none", "#CCCCCC": "#8A8A92"}
INK = "#1C0F15"  # what is written on a pressed button
SHAPES = ("path", "circle", "ellipse", "rect", "polygon")


def local(e):
    return e.tag.split("}")[-1]


def styles(root):
    css = next(e for e in root.iter() if local(e) == "style").text
    return {name: dict(p.split(":") for p in body.split(";") if p) for name, body in re.findall(r"\.(\w+) \{([^}]*)\}", css)}


def write(e, css, pressed, body):
    look = {}
    for c in e.get("class", "").split():
        look.update(css[c])
    fill, line = look.get("fill", "black"), look.get("stroke")
    out = {k: v for k, v in e.attrib.items() if k not in ("class", "id")}
    if "d" in out:
        out["d"] = re.sub(r"\s+", " ", out["d"])
    if pressed:
        written = fill not in PRESSED or (fill == "none" and line)  # a letter or a sign
        out["fill"] = PRESSED.get(fill, INK)
        if line:
            out["stroke"] = INK if written else PRESSED.get(line, INK)
    else:
        out["fill"] = UP.get(fill, fill)
        if line:
            out["stroke"] = BODY_LINE if body and line == "black" else UP.get(line, line)
    if line:
        out["stroke-width"] = "6" if look["stroke-width"] == "4" else look["stroke-width"]
    out["fill-rule"] = look.get("fill-rule", "evenodd")
    return "<%s %s/>\n" % (local(e), " ".join('%s="%s"' % kv for kv in out.items()))


def main(folder):
    for pad, (file, box, buttons) in PADS.items():
        root = ET.parse(folder + "/" + file).getroot()
        css = styles(root)
        found = set()
        parts = {"body": "", "up": "", "down": ""}

        def walk(e, button):
            name = e.get("id")
            if name in buttons:
                found.add(name)
                button = name
            # A PlayStation pad's shoulder: the lower shape; the trigger above it is the body's, as are the
            # sticks' wells and the touchpad's fine dots left out.
            if local(e) in SHAPES:
                if e.get("width") == "2048.001" or (local(e) == "path" and len(e.get("d")) > 20000):
                    return
                well = "fil2" in e.get("class", "")
                trigger = pad == "playstation" and button and "Shoulder" in button and e is not first[button]
                if button and not well and not trigger:
                    parts["up"] += write(e, css, False, False)
                    parts["down"] += write(e, css, True, False)
                else:
                    parts["body"] += write(e, css, False, True)
            for child in e:
                walk(child, button)

        first = {g.get("id"): next(iter(g), None) for g in root.iter() if local(g) == "g"}
        walk(root, None)
        assert found == buttons, buttons - found
        for kind, text in parts.items():
            with open(f"frontend/qt/art/controllers/{pad}-{kind}.svg", "w", encoding="utf-8", newline="\n") as f:
                f.write('%s<svg xmlns="http://www.w3.org/2000/svg" width="%d" height="%d" viewBox="%d %d %d %d">\n%s</svg>\n'
                        % (NOTE, box[2] // 3, box[3] // 3, *box, text))


main(sys.argv[1])
