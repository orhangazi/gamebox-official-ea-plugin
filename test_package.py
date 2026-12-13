"""Offline checks. No EA account, network or client launch required."""
from pathlib import Path
from tempfile import TemporaryDirectory
import json
import subprocess
import sys
from urllib.parse import urlsplit, parse_qs

exe = Path(sys.argv[1]).resolve()


def rpc(method, valid=True, **params):
    request = dict(jsonrpc="2.0", id=41, method=method, params=params)
    p = subprocess.run([str(exe)], input=json.dumps(request)+"\n", text=True,
                       encoding="utf8", capture_output=True, timeout=10)
    value = json.loads(p.stdout)
    assert value["id"] == 41 and value["jsonrpc"] == "2.0"
    assert (p.returncode == 0) == valid and ("error" in value) != valid
    return value.get("result")


assert rpc("initialize")["platform"] == "ea"
for method in ("install", "launch"):
    uri = urlsplit(rpc(method, gameId="EA:1,EA2")["url"])
    assert (uri.scheme, uri.netloc, uri.path) == ("origin2", "game", "/launch/")
    query = {"offerIds":["EA:1,EA2"]}
    if method == "install":
        query["autoDownload"] = ["1"]
    assert parse_qs(uri.query) == query
for game in ("", "../1", "EA1,,EA2", "abc&autoDownload=1", "abc\n"):
    rpc("launch", False, gameId=game)
rpc("getLibrary", False)
with TemporaryDirectory() as directory:
    root = Path(directory)
    game = root/"Sample"
    xml = game/"__Installer"/"installerdata.xml"
    xml.parent.mkdir(parents=True)
    xml.write_text("<game><gameTitle>Example</gameTitle><contentID>EA1</contentID><contentID>EA2</contentID></game>")
    folders = [dict(path=str(root)), dict(path=str(game))]
    found = rpc("getInstalledGames", folders=folders)
    assert len(found["games"]) == 1 and found["games"][0]["name"] == "Example"
    assert Path(found["installed"]["EA1,EA2"]["path"]) == game
    xml.write_text("<game>")
    assert "fileError" in rpc("getInstalledGames", folders=folders)
print("EA package OK")
