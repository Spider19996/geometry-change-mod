#!/usr/bin/python3 -I
"""Shown at login and right after a failed build; does nothing otherwise."""
import os
import sys

FAILED = os.environ.get("FAILED", "/var/lib/geometry-change-mod/failed")
LOG = os.environ.get("LOG", "/var/log/geometry-change-mod.log")
if not os.path.isfile(FAILED):
    sys.exit(0)

from PyQt6.QtCore import QLocale, Qt, QTimer
from PyQt6.QtGui import QFontDatabase, QIcon
from PyQt6.QtWidgets import QApplication, QDialog, QHBoxLayout, QLabel, QPlainTextEdit, QPushButton, QVBoxLayout

app = QApplication(sys.argv)
german = QLocale.system().language() == QLocale.Language.German


def tr(de, en):
    return de if german else en


try:
    with open(LOG, errors="replace") as file:
        log = file.read()
except OSError as error:
    log = str(error)

dialog = QDialog()
dialog.setWindowTitle("Geometry Change Mod")
dialog.setWindowIcon(QIcon.fromTheme("dialog-warning"))
layout = QVBoxLayout(dialog)
message = QLabel(tr(
    "Geometry Change Mod konnte für die neue KWin-Version nicht gebaut werden "
    "und läuft deshalb nicht.\n\n"
    "Vielleicht gibt es auf GitHub schon eine neue .deb des Mods.\n"
    "Bis dahin kannst du „Wabernde Fenster“ wieder einschalten.",
    "Geometry Change Mod could not be built for the new KWin version "
    "and therefore does not run.\n\n"
    "There may already be a newer .deb of the mod on GitHub.\n"
    "Until then you can enable Wobbly Windows again.",
))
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
show = QPushButton(tr("Protokoll anzeigen", "Show log"))
copy = QPushButton(tr("Protokoll kopieren", "Copy log"))
close = QPushButton(tr("Schließen", "Close"))
for button in (show, copy, close):
    buttons.addWidget(button)
layout.addLayout(buttons)


def toggle():
    visible = view.isHidden()
    view.setVisible(visible)
    show.setText(tr("Protokoll ausblenden", "Hide log") if visible else tr("Protokoll anzeigen", "Show log"))
    dialog.adjustSize()


def copy_log():
    app.clipboard().setText(log)
    copy.setText(tr("Kopiert!", "Copied!"))
    QTimer.singleShot(2000, lambda: copy.setText(tr("Protokoll kopieren", "Copy log")))


show.clicked.connect(toggle)
copy.clicked.connect(copy_log)
close.clicked.connect(dialog.accept)
dialog.exec()
