// The dialogs Automation scripts make with aegisub.dialog.display (Aegisub's auto4_lua_dialog.cpp and
// ProgressSink::ShowDialog): label, edit, intedit, floatedit, textbox, dropdown, checkbox, color,
// coloralpha and alpha controls on a grid, with the script's buttons below them.
//
// What the script asks for is read on the thread it runs on; the window is made and shown on the GUI
// thread, and what was entered goes back to the script on its own thread again.
#pragma once

#include <QString>

#include <libaegisub/color.h>

#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

struct lua_State;
class QDialog;
class QLayout;
class QWidget;

namespace suble_qt::automation {

class ScriptDialog {
public:
	/// What Aegisub's string_to_wx_id knows of a button's role, in "button_ids"
	enum ButtonId { None = -1, Ok, Yes, Save, Apply, Close, No, Cancel, Help, ContextHelp };

	struct Control {
		enum Class { Label, Edit, IntEdit, FloatEdit, Textbox, Dropdown, Checkbox, Color, ColorAlpha };
		Class kind = Label;
		std::string name, hint;
		int x = 0, y = 0, width = 1, height = 1;
		std::string label;                ///< label and checkbox
		std::string text;                 ///< edit, textbox, dropdown
		std::vector<std::string> items;   ///< dropdown
		int int_value = 0, int_min = 0, int_max = 0;
		double double_value = 0, double_min = 0, double_max = 0, step = 0;
		bool bool_value = false;
		agi::Color color;

		bool CanSerialiseValue() const { return kind != Label; }
		std::string SerialiseValue() const;
		void UnserialiseValue(std::string_view serialised);
		void LuaReadBack(lua_State *L) const;
	};

	/// Read the dialog table at stack index 1 (and the button list at 2 and their ids at 3, with
	/// buttons), as Aegisub's LuaDialog does. Raises a Lua error for a table it cannot make a dialog of.
	ScriptDialog(lua_State *L, bool include_buttons);

	/// Show it modally (call it from the script's thread; the window is made on the GUI thread)
	void Show(QWidget *parent, QString const &title);
	/// The controls on their grid, in a panel of their own (LuaDialog::CreateWindow without buttons):
	/// an export filter's settings in the Export dialog. GUI thread.
	QWidget *CreateWindow(QWidget *parent);
	/// Take in what was entered in the panel (wxWindow::TransferDataFromWindow). GUI thread.
	void TransferFromWindow();
	/// Put the pressed button (with buttons) and the table of values on the stack; returns how many
	int LuaReadBack(lua_State *L);

	/// "name1:value1|name2:value2", as Aegisub keeps an export filter's settings
	std::string Serialise() const;
	void Unserialise(std::string const &serialised);

	std::vector<Control> const &Controls() const { return controls_; }

private:
	void ShowOnGui(QWidget *parent, QString const &title);

	QLayout *CreateGrid();

	std::vector<Control> controls_;
	std::vector<std::function<void()>> transfer_from_window_;   ///< the validators' TransferFromWindow
	std::vector<std::pair<int, std::string>> buttons_;
	bool use_buttons_;
	int button_pushed_ = -1;
};

/// For the tests: called with each script dialog as it opens, on the GUI thread
void SetScriptDialogObserver(std::function<void(QDialog *dialog)> observer);

}
