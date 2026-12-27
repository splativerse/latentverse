"""The local scene path works without any domain or engine dependencies."""
import json
import subprocess
import sys


def run(*args, data="", reject=False):
    result = subprocess.run([sys.argv[1], *args], input=data, text=True, capture_output=True)
    if reject:
        assert result.returncode and result.stderr and not result.stdout, result
        return result.stderr
    else:
        assert result.returncode == 0, result
        return json.loads(result.stdout)


missing = run("--path", "sun", data='{"id":"sun","kind":"star"}', reject=True)
assert "line 1" in missing and "sun requires unregistered kind star" in missing, missing
base = run("--schema")
assert base["kinds"] == ["frame", "scene"]
assert not base["extensions"] and not base["providers"] and not base["capabilities"]
assert {p["name"] for p in base["properties"]} == {"present", "order", "x", "y", "z", "asset", "generator"}
world = """{"id":"box","kind":"scene","asset":"studio/box"}
{"id":"gem","kind":"scene","parent":"box","asset":"stone","x":10,"y":0,"z":0}
"""
assert run("--resolve", "box", data=world)["source"]["parent"] == "world"
assert run("--inspect", "gem.x", data=world)["value"] == 10
register = ["--register", "example", "camera\nshape\nlight color\nphysics"]
registered = run(*register, "--schema")
assert registered["kinds"] == base["kinds"]
assert registered["capabilities"][0]["provider"] == "example"
assert {"name": "light", "fields": ["color"]} in registered["capabilities"][0]["forms"]
request = run(*register, "--resolve", "gem", data=world)
assert request["source"]["parent"] == "box" and request["source"]["value"] == "stone"
assert request["capabilities"] == registered["capabilities"]
run(*register, *register, "--schema", reject=True)
run("--register", "bad", "camera\ncamera", "--schema", reject=True)
for bad in (world.replace('"z":0', '"z":"bad"'), world.replace('"x":10,', ''),
            world.replace('"x":10', '"latitude":0'), world.replace('"box","kind":"scene"', '"box","kind":"other"'),
            world.replace('"stone"', '"../stone"'), world.replace('"stone"', '"stone","generator":"also"')):
    run("--resolve", "gem", data=bad, reject=True)

assert [e["id"] for e in run("--path", "gem", data=world)] == ["world", "box", "gem"]
run("--path", "world", data='{"id":"world","parent":"gem"}', reject=True)
