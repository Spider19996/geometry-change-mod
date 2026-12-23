#!/usr/bin/python3 -I
"""Run at login: tells the user about a newer release. Never downloads or installs by itself."""
import datetime
import json
import os
import re
import subprocess
import sys
import time
import urllib.request

REPO = "https://github.com/Spider19996/geometry-change-mod"
API = os.environ.get("API", "https://api.github.com/repos/Spider19996/geometry-change-mod/releases/latest")
STATE = os.environ.get("STATE") or os.path.expanduser("~/.local/state/geometry-change-mod-update.json")

try:
    with open(STATE) as file:
        state = json.load(file)
except (OSError, ValueError):
    state = {}


def save():
    os.makedirs(os.path.dirname(STATE), exist_ok=True)
    with open(STATE, "w") as file:
        json.dump(state, file)


# the same switch as in the effect's settings
CONFIG = ["--file", "kwinrc", "--group", "Effect-wobblywindows", "--key", "CheckForUpdates"]
enabled = subprocess.run(["kreadconfig6", *CONFIG, "--default", "true"], capture_output=True, text=True).stdout

today = datetime.date.today().isoformat()
if enabled.strip() == "false" or state.get("checked") == today:
    sys.exit(0)

installed = os.environ.get("INSTALLED") or subprocess.run(
    ["dpkg-query", "-W", "-f=${Version}", "geometry-change-mod"], capture_output=True, text=True).stdout
if not installed:
    sys.exit(0)

request = urllib.request.Request(API, headers={"User-Agent": "geometry-change-mod"})
# the network may not be up right after login: try soon, then keep trying for a while
delay = float(os.environ.get("DELAY", "5"))
for attempt in range(12):
    time.sleep(delay if attempt == 0 else 2 * delay)
    try:
        with urllib.request.urlopen(request, timeout=20) as response:
            release = json.load(response)
        latest = release["tag_name"].removeprefix("v")
        assets = [asset["browser_download_url"] for asset in release["assets"]]
        break
    except (OSError, ValueError, KeyError, TypeError, AttributeError):
        pass
else:
    sys.exit(0)  # offline or unexpected answer: try again at the next login

state["checked"] = today
save()
if not re.fullmatch(r"[0-9][0-9A-Za-z.+~-]*", latest) or state.get("notified") == latest:
    sys.exit(0)
if subprocess.run(["dpkg", "--compare-versions", latest, "gt", installed]).returncode != 0:
    sys.exit(0)
# only ever open pages of this project
url = next((a for a in assets if a.startswith(REPO + "/releases/download/") and a.endswith(".deb")),
           REPO + "/releases/latest")

from PyQt6.QtCore import QLocale, QUrl
from PyQt6.QtGui import QDesktopServices, QIcon
from PyQt6.QtWidgets import QApplication, QCheckBox, QMessageBox

app = QApplication(sys.argv)
german = QLocale.system().language() == QLocale.Language.German


def tr(de, en):
    return de if german else en


box = QMessageBox()
box.setWindowTitle("Geometry Change Mod")
box.setWindowIcon(QIcon.fromTheme("system-software-update"))
box.setIcon(QMessageBox.Icon.Information)
box.setText(tr(f"Version {latest} ist verfügbar (installiert: {installed}).",
               f"Version {latest} is available (installed: {installed})."))
box.setInformativeText(tr("Lade die neue .deb herunter und installiere sie.",
                          "Download the new .deb and install it."))
never = QCheckBox(tr("Nicht mehr nach Updates suchen", "Stop checking for updates"))
box.setCheckBox(never)
download = box.addButton(tr("Herunterladen", "Download"), QMessageBox.ButtonRole.AcceptRole)
box.addButton(tr("Später", "Later"), QMessageBox.ButtonRole.RejectRole)
box.exec()

state["notified"] = latest
save()
if never.isChecked():
    subprocess.run(["kwriteconfig6", *CONFIG, "--type", "bool", "false"])
if box.clickedButton() == download:
    QDesktopServices.openUrl(QUrl(url))
