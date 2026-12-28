#!/usr/bin/env python3
"""Read --schema JSON on stdin and write a self-contained HTML reference on stdout."""
from html import escape
import json
import sys


def text(value):
    return escape(str(value))


def table(headings, rows):
    print("<table><thead><tr>" + "".join(f"<th>{text(h)}</th>" for h in headings) + "</tr></thead><tbody>")
    for row in rows:
        print("<tr>" + "".join(f"<td>{text(v)}</td>" for v in row) + "</tr>")
    print("</tbody></table>")


def interval(rule):
    if "range" not in rule:
        return "—"
    r = rule["range"]
    lo, hi = r["least"], r["most"]
    left = "(" if r["open"] or lo is None else "["
    right = ")" if r["open"] or hi is None else "]"
    return f"{left}{lo if lo is not None else '−∞'}, {hi if hi is not None else '∞'}{right}"


def report(s):
    if s["format"] != "latentverse.schema/1":
        raise ValueError("unsupported schema format")
    print("""<!doctype html><html lang="en"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Latentverse · Graph registry</title>
<style>
*{box-sizing:border-box}body{margin:0 auto;padding:3vw;max-width:1240px;background:#f6f5ef;color:#193431;
font:16px/1.5 system-ui,sans-serif}header{background:#113836;color:white;padding:25px 3%;border-radius:12px}
small{color:#9de7c7;letter-spacing:.12em;font-weight:700}h1{font-size:32px;margin:4px 0}
h2{font-size:21px;margin:30px 0 8px}nav{display:flex;gap:18px;flex-wrap:wrap;padding:14px 0}
a{color:#005e56}section{overflow:auto}table{font-size:14px;width:100%;border-collapse:collapse;
background:#fff;border-bottom:1px solid #cadad2}th,td{text-align:left;vertical-align:top;padding:9px 12px;
border-top:1px solid #dce5dc}th{background:#e1ebe2}td:first-child{font-family:monospace;color:#07554f;
min-width:10em}input{margin:0 0 12px;width:min(100%,480px);border:1px solid #90ada5;border-radius:6px;
font:inherit;padding:8px 12px}tr[hidden]{display:none}
</style><header><small>LATENTVERSE / GRAPH REGISTRY</small>""")
    print(f'<h1>{text(s["module"])} · version {text(s["version"])}</h1>')
    print(f'{len(s["kinds"])} kinds &nbsp; / &nbsp; {len(s["properties"])} property rules &nbsp; / &nbsp; {len(s["providers"])} point providers</header>')
    print('<nav><a href="#edges">Relationships</a><a href="#references">References</a><a href="#modules">Requirements</a><a href="#capabilities">Engine capabilities</a><a href="#providers">Point providers</a><a href="#updates">Input changes</a><a href="#rules">Property rules</a></nav>')
    print('<h2 id="edges">Allowed relationships</h2><section>')
    print(f'<p>Root <b>{text(s["root"]["id"])}</b> · Presence rule <b>{text(s["presence"])}</b> · Sibling order <b>{text(s["order"])}</b></p>')
    table(["Parent", "Child", "Source", "Count rule", "ID prefix"],
          ((e["parent"], c["child"], "Generated or named" if c["generated"] else "Named only",
            c["count"] or "—", c["prefix"] or "—") for e in s["edges"] for c in e["children"]))
    print('</section><h2 id="references">References across frames</h2><section>')
    table(["Source kinds", "Relationship", "Target kinds"],
          ((", ".join(p["kinds"]), p["name"], ", ".join(p["targets"])) for p in s["properties"] if p.get("targets")))
    print('</section><h2 id="modules">Extension requirements</h2><section>')
    table(["Extension", "Requires", "Kind or provider", "Name or child", "Unit", "Required fields"],
          ((ext["name"], r["type"], r["kind"], r["name"], r["unit"], ", ".join(r.get("fields", [])))
           for ext in s["extensions"] for r in ext["requires"]))
    print('</section><h2 id="capabilities">Engine capabilities</h2><section>')
    table(["Provider", "Form", "Advertised fields"],
          ((p["provider"], f["name"], ", ".join(f["fields"]) or "—")
           for p in s.get("capabilities", []) for f in p["forms"]))
    print('</section><h2 id="providers">Point providers</h2><section>')
    table(["Provider", "Target kinds", "Unit", "Support", "Filter", "Revision", "Method"],
          ((p["name"], ", ".join(p["kinds"]), p["unit"], "Point and area" if p["footprints"] else "Point",
            "Adjustable" if p.get("acceptsResolution") else "—", p.get("revision", ""), p.get("method", ""))
           for p in s["providers"]))
    print('</section><h2 id="updates">Input changes</h2><section>')
    table(["Operation", "Contract"], ((k, json.dumps(v, ensure_ascii=False) if not isinstance(v, str) else v)
                                      for k, v in s["mutations"].items()))
    print('</section><h2 id="rules">Property rules</h2><input type="search" placeholder="Filter by kind, property, unit or explanation" aria-label="Filter property rules"><section>')
    table(["Name", "Kinds", "Unit", "Range", "Part", "Explanation"],
          ((p["name"], ", ".join(p["kinds"]), p["unit"], interval(p), p["part"], p["from"]) for p in s["properties"]))
    print("""</section><script>
const input = document.querySelector('input')
const rows = document.querySelectorAll('#rules ~ section tbody tr')
input.addEventListener('input', () => {
  for (const row of rows) row.hidden = !row.textContent.toLowerCase().includes(input.value.trim().toLowerCase())
})
</script></html>""")


if __name__ == "__main__":
    report(json.load(sys.stdin))
