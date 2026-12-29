#!/usr/bin/env python3
"""Fill a Qt .ts file from a Python dictionary of translations.

    ts_fill.py translations/rollmgr_zh_CN.ts my_translations.py

my_translations.py must define ZH = {"English source": "translation", ...} and
optionally ZH_CTX = {("Context", "English source"): "translation"}.
Messages without a translation stay "unfinished" (lrelease then falls back to English).
Prints the sources that are still untranslated.
"""
import importlib.util
import sys
import xml.etree.ElementTree as ET


def main(ts_path, dict_path):
    spec = importlib.util.spec_from_file_location("tr_dict", dict_path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    table = getattr(mod, "ZH")
    by_ctx = getattr(mod, "ZH_CTX", {})

    tree = ET.parse(ts_path)
    missing = []
    for ctx in tree.getroot().findall("context"):
        cname = ctx.find("name").text
        for msg in ctx.findall("message"):
            src = msg.find("source").text
            tr = by_ctx.get((cname, src), table.get(src))
            node = msg.find("translation")
            if tr is None:
                missing.append((cname, src))
                continue
            node.attrib.pop("type", None)
            for child in list(node):
                node.remove(child)
            if msg.get("numerus") == "yes":
                node.text = None
                nf = ET.SubElement(node, "numerusform")
                nf.text = tr
            else:
                node.text = tr
    tree.write(ts_path, encoding="utf-8", xml_declaration=True)
    with open(ts_path, "r", encoding="utf-8") as f:
        data = f.read()
    data = data.replace("<?xml version='1.0' encoding='utf-8'?>", '<?xml version="1.0" encoding="utf-8"?>\n<!DOCTYPE TS>', 1)
    with open(ts_path, "w", encoding="utf-8") as f:
        f.write(data)
    for c, s in missing:
        print("untranslated: [%s] %r" % (c, s))
    return 1 if missing else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1], sys.argv[2]))
