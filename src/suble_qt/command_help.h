#pragma once

#include <QString>

#include <string>

namespace suble_qt {

/// What a command does, as Aegisub's command says it (its STR_HELP): the help a menu entry shows in the
/// status bar and the Hotkeys page shows beside the command. Empty for a command with none here.
QString CommandHelp(std::string const &name);

}
