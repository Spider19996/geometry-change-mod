#!/usr/bin/python3 -I
"""Shown at login and right after a failed build; does nothing otherwise."""
import os
import sys

FAILED = os.environ.get("FAILED", "/var/lib/geometry-change-mod/failed")
LOG = os.environ.get("LOG", "/var/log/geometry-change-mod.log")
if not os.path.isfile(FAILED):
    sys.exit(0)

from PyQt6.QtCore import Qt, QTimer
from PyQt6.QtGui import QFontDatabase, QIcon
from PyQt6.QtWidgets import QApplication, QDialog, QHBoxLayout, QLabel, QPlainTextEdit, QPushButton, QVBoxLayout

app = QApplication(sys.argv)
try:
    with open(LOG, errors="replace") as file:
        log = file.read()
except OSError as error:
    log = str(error)

dialog = QDialog()
dialog.setWindowTitle("Geometry Change Mod")
dialog.setWindowIcon(QIcon.fromTheme("dialog-warning"))
layout = QVBoxLayout(dialog)
message = QLabel(
    "Geometry Change Mod konnte für die neue KWin-Version nicht gebaut werden "
    "und läuft deshalb nicht.\n\n"
    "Vielleicht gibt es schon ein Update des Mods: git pull && ./install.sh\n"
    "Bis dahin kannst du „Wabernde Fenster“ wieder einschalten."
)
message.setWordWrap(True)
message.setMinimumWidth(520)
icon = QLabel()
icon.setPixmap(QIcon.fromTheme("dialog-warning").pixmap(48, 48))
header = QHBoxLayout()
header.addWidget(icon, alignment=Qt.AlignmentFlag.AlignTop)
header.addWidget(message, 1)
layout.addLayout(header)

view = QPlainTextEdit(log)
view.setReadOnly(True)
view.setFont(QFontDatabase.systemFont(QFontDatabase.SystemFont.FixedFont))
view.setMinimumHeight(320)
view.hide()
layout.addWidget(view)

buttons = QHBoxLayout()
show = QPushButton("Protokoll anzeigen")
copy = QPushButton("Protokoll kopieren")
close = QPushButton("Schließen")
for button in (show, copy, close):
    buttons.addWidget(button)
layout.addLayout(buttons)


def toggle():
    visible = view.isHidden()
    view.setVisible(visible)
    show.setText("Protokoll ausblenden" if visible else "Protokoll anzeigen")
    dialog.adjustSize()


def copy_log():
    app.clipboard().setText(log)
    copy.setText("Kopiert!")
    QTimer.singleShot(2000, lambda: copy.setText("Protokoll kopieren"))


show.clicked.connect(toggle)
copy.clicked.connect(copy_log)
close.clicked.connect(dialog.accept)
dialog.exec()
