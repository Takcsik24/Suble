#pragma once

// The hotkeys, as Aegisub keeps them (src/hotkey.cpp): libaegisub's agi::hotkey::Hotkey, read from
// ?user/hotkey.json with Suble's own default_hotkey.json behind it, and the key names that file uses.

#include <QKeySequence>
#include <QString>

#include <string>

class QKeyEvent;

namespace agi::hotkey { class Hotkey; }

namespace suble_qt::hotkeys {

/// Aegisub's hotkey::inst, made the first time it is asked for.
agi::hotkey::Hotkey &Inst();

/// Read the hotkeys again from this file (the tests' own), or from ?user/hotkey.json when it is empty.
void UseFile(QString const &file);

/// Aegisub's keypress_to_str: "Ctrl-Alt-Shift-" and then the key, "A", "F2", "KP_Add", "Enter"...
/// A key Aegisub has no name for leaves only the modifiers, as it does there.
std::string KeypressToStr(QKeyEvent const &event);

/// The key sequence for one of those strings, for a menu to show beside its entry. Empty if Qt
/// cannot name the key.
QKeySequence ToKeySequence(std::string const &combo);

}
