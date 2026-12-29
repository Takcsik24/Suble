#include "hotkeys.h"

#include "options.h"

#include <libaegisub/hotkey.h>
#include <libaegisub/path.h>

#include <QFile>
#include <QKeyEvent>

#include <map>
#include <memory>

namespace suble_qt::hotkeys {
namespace {

QString &OwnFile() {
	static QString file;
	return file;
}

std::unique_ptr<agi::hotkey::Hotkey> &Instance() {
	static std::unique_ptr<agi::hotkey::Hotkey> inst;
	return inst;
}

std::string DefaultConfig() {
	// Aegisub builds the macOS copy with its own file (libresrc/osx/default_hotkey.json)
#ifdef Q_OS_MACOS
	QFile file(QStringLiteral(":/suble/default_hotkey_osx.json"));
#else
	QFile file(QStringLiteral(":/suble/default_hotkey.json"));
#endif
	if (!file.open(QIODevice::ReadOnly)) return "{}";
	return file.readAll().toStdString();
}

agi::fs::path ConfigFile() {
	if (!OwnFile().isEmpty()) return agi::fs::path(OwnFile().toStdString());
	if (config::path) return config::path->Decode("?user/hotkey.json");
	return {};
}

// Aegisub's keycode_name (src/hotkey.cpp), from Qt's keys: the names its hotkey.json uses.
const char *KeyName(int key, bool keypad) {
	if (keypad) {
		switch (key) {
		case Qt::Key_0: return "KP_0";
		case Qt::Key_1: return "KP_1";
		case Qt::Key_2: return "KP_2";
		case Qt::Key_3: return "KP_3";
		case Qt::Key_4: return "KP_4";
		case Qt::Key_5: return "KP_5";
		case Qt::Key_6: return "KP_6";
		case Qt::Key_7: return "KP_7";
		case Qt::Key_8: return "KP_8";
		case Qt::Key_9: return "KP_9";
		case Qt::Key_Space: return "KP_Space";
		case Qt::Key_Tab: return "KP_Tab";
		case Qt::Key_Enter:
		case Qt::Key_Return: return "KP_Enter";
		case Qt::Key_Home: return "KP_Home";
		case Qt::Key_Left: return "KP_Left";
		case Qt::Key_Up: return "KP_Up";
		case Qt::Key_Right: return "KP_Right";
		case Qt::Key_Down: return "KP_Down";
		case Qt::Key_PageUp: return "KP_PageUp";
		case Qt::Key_PageDown: return "KP_PageDown";
		case Qt::Key_End: return "KP_End";
		case Qt::Key_Clear: return "KP_Begin";
		case Qt::Key_Insert: return "KP_insert";   // sic, as Aegisub spells it
		case Qt::Key_Delete: return "KP_Delete";
		case Qt::Key_Equal: return "KP_Equal";
		case Qt::Key_Asterisk: return "KP_Multiply";
		case Qt::Key_Plus: return "KP_Add";
		case Qt::Key_Minus: return "KP_Subtract";
		case Qt::Key_Period:
		case Qt::Key_Comma: return "KP_Decimal";
		case Qt::Key_Slash: return "KP_Divide";
		default: break;
		}
	}
	switch (key) {
	case Qt::Key_Backspace: return "Backspace";
	case Qt::Key_Tab:
	case Qt::Key_Backtab: return "Tab";
	case Qt::Key_Return:
	case Qt::Key_Enter: return "Enter";
	case Qt::Key_Escape: return "Escape";
	case Qt::Key_Space: return "Space";
	case Qt::Key_Delete: return "Delete";
	case Qt::Key_Shift: return "Shift";
	case Qt::Key_Alt: return "Alt";
	case Qt::Key_Control: return "Control";
	case Qt::Key_Pause: return "Pause";
	case Qt::Key_End: return "End";
	case Qt::Key_Home: return "Home";
	case Qt::Key_Left: return "Left";
	case Qt::Key_Up: return "Up";
	case Qt::Key_Right: return "Right";
	case Qt::Key_Down: return "Down";
	case Qt::Key_Print: return "Print";
	case Qt::Key_Insert: return "Insert";
	case Qt::Key_NumLock: return "Num_Lock";
	case Qt::Key_ScrollLock: return "Scroll_Lock";
	case Qt::Key_PageUp: return "PageUp";
	case Qt::Key_PageDown: return "PageDown";
	default: break;
	}
	if (key >= Qt::Key_F1 && key <= Qt::Key_F24) {
		static const char *const f[] = {"F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F10", "F11", "F12",
		                                "F13", "F14", "F15", "F16", "F17", "F18", "F19", "F20", "F21", "F22",
		                                "F23", "F24"};
		return f[key - Qt::Key_F1];
	}
	return "";
}

// The other way, for the menus
std::map<std::string, std::pair<int, bool>, std::less<>> const &KeysByName() {
	static const auto keys = [] {
		std::map<std::string, std::pair<int, bool>, std::less<>> keys;
		for (bool keypad : {false, true}) {
			for (int key : {Qt::Key_0, Qt::Key_1, Qt::Key_2, Qt::Key_3, Qt::Key_4, Qt::Key_5, Qt::Key_6, Qt::Key_7,
			                Qt::Key_8, Qt::Key_9, Qt::Key_Space, Qt::Key_Tab, Qt::Key_Return, Qt::Key_Home,
			                Qt::Key_Left, Qt::Key_Up, Qt::Key_Right, Qt::Key_Down, Qt::Key_PageUp, Qt::Key_PageDown,
			                Qt::Key_End, Qt::Key_Clear, Qt::Key_Insert, Qt::Key_Delete, Qt::Key_Equal,
			                Qt::Key_Asterisk, Qt::Key_Plus, Qt::Key_Minus, Qt::Key_Period, Qt::Key_Slash,
			                Qt::Key_Backspace, Qt::Key_Escape, Qt::Key_Pause, Qt::Key_Print, Qt::Key_NumLock,
			                Qt::Key_ScrollLock}) {
				const std::string name = KeyName(key, keypad);
				if (!name.empty() && (!keypad || name.rfind("KP_", 0) == 0)) keys.emplace(name, std::make_pair(key, keypad));
			}
		}
		for (int key = Qt::Key_F1; key <= Qt::Key_F24; ++key) keys.emplace(KeyName(key, false), std::make_pair(key, false));
		keys["Enter"] = {Qt::Key_Return, false};
		keys["KP_Enter"] = {Qt::Key_Enter, true};
		return keys;
	}();
	return keys;
}

}

agi::hotkey::Hotkey &Inst() {
	auto &inst = Instance();
	if (!inst) inst = std::make_unique<agi::hotkey::Hotkey>(ConfigFile(), DefaultConfig());
	return *inst;
}

void UseFile(QString const &file) {
	OwnFile() = file;
	Instance().reset();
}

std::string KeypressToStr(QKeyEvent const &event) {
	const Qt::KeyboardModifiers mods = event.modifiers();
	const int key = event.key();
	bool keypad = mods & Qt::KeypadModifier;
#ifdef Q_OS_MACOS
	// Qt marks the arrows and the keys above them as keypad keys on a Mac, whose keyboards have them apart
	switch (key) {
	case Qt::Key_Left: case Qt::Key_Right: case Qt::Key_Up: case Qt::Key_Down:
	case Qt::Key_Home: case Qt::Key_End: case Qt::Key_PageUp: case Qt::Key_PageDown:
	case Qt::Key_Delete: case Qt::Key_Insert:
		keypad = false;
		break;
	default: break;
	}
#endif

	std::string combo;
	if (mods & Qt::ControlModifier) combo.append("Ctrl-");
	if (mods & Qt::AltModifier) combo.append("Alt-");
	if (mods & Qt::ShiftModifier) combo.append("Shift-");

	if (keypad) {
		const std::string name = KeyName(key, true);
		if (name.rfind("KP_", 0) == 0) return combo + name;
	}
	if (key > 32 && key < 127) return combo + char(key);
	return combo + KeyName(key, false);
}

QKeySequence ToKeySequence(std::string const &combo) {
	std::string_view rest = combo;
	Qt::KeyboardModifiers mods;
	for (;;) {
		if (rest.size() > 5 && rest.substr(0, 5) == "Ctrl-") { mods |= Qt::ControlModifier; rest.remove_prefix(5); }
		else if (rest.size() > 4 && rest.substr(0, 4) == "Alt-") { mods |= Qt::AltModifier; rest.remove_prefix(4); }
		else if (rest.size() > 6 && rest.substr(0, 6) == "Shift-") { mods |= Qt::ShiftModifier; rest.remove_prefix(6); }
		else break;
	}
	int key = 0;
	if (rest.size() == 1 && rest[0] > 32 && rest[0] < 127) {
		char c = rest[0];
		if (c >= 'a' && c <= 'z') c = char(c - 'a' + 'A');
		key = c;
	}
	else {
		auto const &names = KeysByName();
		auto it = names.find(rest);
		if (it == names.end()) return {};
		key = it->second.first;
		if (it->second.second) mods |= Qt::KeypadModifier;
	}
	return QKeySequence(QKeyCombination(mods, Qt::Key(key)));
}

}
