// Aegisub's auto4_lua_dialog.cpp for Qt. The controls read the same fields with the same defaults, are
// laid out on the same grid, and give back the same values; see script_dialog.h.
#include "script_dialog.h"

#include "style_editor_dialog.h"

#include <libaegisub/ass/string_codec.h>
#include <libaegisub/log.h>
#include <libaegisub/lua/utils.h>
#include <libaegisub/split.h>
#include <libaegisub/string.h>
#include <libaegisub/util.h>

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QPlainTextEdit>
#include <QPointer>
#include <QPushButton>
#include <QSpinBox>
#include <QThread>
#include <QValidator>
#include <QVBoxLayout>

#include <boost/algorithm/string/case_conv.hpp>

#include <algorithm>
#include <cfloat>
#include <climits>
#include <cmath>
#include <unordered_map>

extern "C" {
#include <lua.h>
}

using namespace agi::lua;

namespace suble_qt::automation {

namespace {

inline void get_if_right_type(lua_State *L, std::string &def) {
	if (lua_isstring(L, -1))
		def = lua_tostring(L, -1);
}

inline void get_if_right_type(lua_State *L, double &def) {
	if (lua_isnumber(L, -1))
		def = lua_tonumber(L, -1);
}

inline void get_if_right_type(lua_State *L, int &def) {
	if (lua_isnumber(L, -1))
		def = lua_tointeger(L, -1);
}

inline void get_if_right_type(lua_State *L, bool &def) {
	if (lua_isboolean(L, -1))
		def = !!lua_toboolean(L, -1);
}

template<class T>
T get_field(lua_State *L, const char *name, T def) {
	lua_getfield(L, -1, name);
	get_if_right_type(L, def);
	lua_pop(L, 1);
	return def;
}

inline std::string get_field(lua_State *L, const char *name) {
	return get_field(L, name, std::string());
}

template<class T>
void read_string_array(lua_State *L, T &cont) {
	lua_for_each(L, [&] {
		if (lua_isstring(L, -1))
			cont.push_back(lua_tostring(L, -1));
	});
}

int string_to_button_id(std::string const& str) {
	static const std::unordered_map<std::string, int> ids = {
		{"ok", ScriptDialog::Ok}, {"yes", ScriptDialog::Yes}, {"save", ScriptDialog::Save},
		{"apply", ScriptDialog::Apply}, {"close", ScriptDialog::Close}, {"no", ScriptDialog::No},
		{"cancel", ScriptDialog::Cancel}, {"help", ScriptDialog::Help}, {"context_help", ScriptDialog::ContextHelp},
	};
	auto it = ids.find(str);
	return it == end(ids) ? -1 : it->second;
}

std::function<void(QDialog *)> &DialogObserver() {
	static std::function<void(QDialog *)> observer;
	return observer;
}

/// wxDialog's Escape and close box: they press the escape button when one is set (SetEscapeId, for a
/// "close" or "no" button), else the Cancel button, else just close the dialog
class Dialog final : public QDialog {
public:
	using QDialog::QDialog;
	QPointer<QPushButton> escape_button;

	void reject() override {
		if (escape_button) escape_button->click();
		else QDialog::reject();
	}
};

QChar DecimalSeparator() {
	const QString sep = QLocale().decimalPoint();
	return sep.isEmpty() ? QChar('.') : sep.front();
}

/// Aegisub's DoubleValidator: only what parses as a number in range can be typed (a lone "-" or "."
/// on the way to one), with the decimal separator of the person's language
class DoubleValidator final : public QValidator {
	double min_, max_;
	QChar sep_;

public:
	DoubleValidator(double min, double max, QObject *parent) : QValidator(parent), min_(min), max_(max), sep_(DecimalSeparator()) { }

	State validate(QString &input, int &) const override {
		if (input.isEmpty()) return Intermediate;
		std::string str = QString(input).replace(sep_, '.').toStdString();
		double parsed;
		bool can_parse = agi::util::try_parse(str, &parsed);
		if ((min_ < 0 && str == "-") || str == ".")
			return Intermediate;
		if (can_parse && parsed >= min_ && parsed <= max_)
			return Acceptable;
		// allow negating an existing value even if it results in being out of range
		if (can_parse && min_ < 0 && str.front() == '-')
			return Intermediate;
		return Invalid;
	}
};

/// DoubleValidator::TransferToWindow: std::to_wstring, with the trailing zeros taken off
QString DoubleText(double value) {
	QString str = QString::fromStdString(std::to_string(value));
	const QChar sep = DecimalSeparator();
	if (sep != '.') str.replace('.', sep);
	if (str.contains(sep)) {
		while (str.endsWith('0'))
			str.chop(1);
	}
	return str;
}

}

// ---- The controls --------------------------------------------------------------------------------

std::string ScriptDialog::Control::SerialiseValue() const {
	switch (kind) {
	case Edit: case Textbox: case Dropdown: return agi::ass::inline_string_encode(text);
	case IntEdit: return std::to_string(int_value);
	case FloatEdit: return std::to_string(double_value);
	case Checkbox: return bool_value ? "1" : "0";
	case Color: return agi::ass::inline_string_encode(color.GetHexFormatted(false));
	case ColorAlpha: return agi::ass::inline_string_encode(color.GetHexFormatted(true));
	case Label: break;
	}
	return {};
}

void ScriptDialog::Control::UnserialiseValue(std::string_view serialised) {
	switch (kind) {
	case Edit: case Textbox: case Dropdown: text = agi::ass::inline_string_decode(serialised); break;
	case IntEdit: int_value = atoi(std::string(serialised).c_str()); break;
	case FloatEdit: double_value = atof(std::string(serialised).c_str()); break;
	case Checkbox: bool_value = serialised != "0"; break;
	case Color: case ColorAlpha: color = std::string_view(agi::ass::inline_string_decode(serialised)); break;
	case Label: break;
	}
}

void ScriptDialog::Control::LuaReadBack(lua_State *L) const {
	switch (kind) {
	// Label doesn't produce output, so let it be nil
	case Label: lua_pushnil(L); break;
	case Edit: case Textbox: case Dropdown: lua_pushstring(L, text.c_str()); break;
	case IntEdit: lua_pushinteger(L, int_value); break;
	case FloatEdit: lua_pushnumber(L, double_value); break;
	case Checkbox: lua_pushboolean(L, bool_value); break;
	case Color: lua_pushstring(L, color.GetHexFormatted(false).c_str()); break;
	case ColorAlpha: lua_pushstring(L, color.GetHexFormatted(true).c_str()); break;
	}
}

// ---- LuaDialog -----------------------------------------------------------------------------------

ScriptDialog::ScriptDialog(lua_State *L, bool include_buttons)
: use_buttons_(include_buttons) {
	// assume top of stack now contains a dialog table
	if (!lua_istable(L, 1))
		error(L, "Cannot create config dialog from something non-table");

	// Ok, so there is a table with controls
	lua_pushvalue(L, 1);
	lua_for_each(L, [&] {
		if (!lua_istable(L, -1))
			error(L, "bad control table entry");

		std::string controlclass = get_field(L, "class");
		boost::to_lower(controlclass);

		// Assume top of stack is a control table (LuaDialogControl)
		Control c;
		c.name = get_field(L, "name");
		c.hint = get_field(L, "hint");
		c.x = get_field(L, "x", 0);
		c.y = get_field(L, "y", 0);
		c.width = get_field(L, "width", 1);
		c.height = get_field(L, "height", 1);

		// Undocumented behaviour, 'value' is also accepted as key for text,
		// mostly so a text control can stand in for other things.
		auto read_edit = [&] {
			c.text = get_field(L, "value");
			c.text = get_field(L, "text", c.text);
		};

		// Check control class and create relevant control
		if (controlclass == "label") {
			c.kind = Control::Label;
			c.label = get_field(L, "label");
		}
		else if (controlclass == "edit" || controlclass == "alpha") {   // alpha: Aegisub's FIXME, an edit
			c.kind = Control::Edit;
			read_edit();
		}
		else if (controlclass == "intedit") {
			c.kind = Control::IntEdit;
			read_edit();
			c.int_value = get_field(L, "value", 0);
			c.int_min = get_field(L, "min", INT_MIN);
			c.int_max = get_field(L, "max", INT_MAX);
			if (c.int_min >= c.int_max) {
				c.int_max = INT_MAX;
				c.int_min = INT_MIN;
			}
		}
		else if (controlclass == "floatedit") {
			c.kind = Control::FloatEdit;
			read_edit();
			c.double_value = get_field(L, "value", 0.0);
			c.double_min = get_field(L, "min", -DBL_MAX);
			c.double_max = get_field(L, "max", DBL_MAX);
			c.step = get_field(L, "step", 0.0);
			if (c.double_min >= c.double_max) {
				c.double_max = DBL_MAX;
				c.double_min = -DBL_MAX;
			}
			if (c.step != 0.0) {
				c.double_min = c.double_min == -DBL_MAX ? 0.0 : c.double_min;
				c.double_max = c.double_max == DBL_MAX ? 100.0 : c.double_max;
			}
		}
		else if (controlclass == "textbox") {
			c.kind = Control::Textbox;
			read_edit();
		}
		else if (controlclass == "dropdown") {
			c.kind = Control::Dropdown;
			c.text = get_field(L, "value");
			lua_getfield(L, -1, "items");
			read_string_array(L, c.items);
		}
		else if (controlclass == "checkbox") {
			c.kind = Control::Checkbox;
			c.label = get_field(L, "label");
			c.bool_value = get_field(L, "value", false);
		}
		else if (controlclass == "color" || controlclass == "coloralpha") {
			c.kind = controlclass == "color" ? Control::Color : Control::ColorAlpha;
			c.color = agi::Color(get_field(L, "value"));
		}
		else
			error(L, "bad control table entry");

		LOG_D("automation/lua/dialog") << "created control: '" << c.name << "', (" << c.x << "," << c.y << ")(" << c.width << "," << c.height << "), " << c.hint;
		controls_.push_back(std::move(c));
	});

	if (include_buttons && lua_istable(L, 2)) {
		lua_pushvalue(L, 2);
		lua_for_each(L, [&]{
			buttons_.emplace_back(-1, check_string(L, -1));
		});
	}

	if (include_buttons && lua_istable(L, 3)) {
		lua_pushvalue(L, 3);
		lua_for_each(L, [&]{
			int id = string_to_button_id(check_string(L, -2));
			std::string label = check_string(L, -1);
			auto btn = std::find_if(buttons_.begin(), buttons_.end(),
				[&](std::pair<int, std::string>& btn) { return btn.second == label; });
			if (btn == end(buttons_))
				error(L, "Invalid button for id %s", lua_tostring(L, -2));
			btn->first = id;
		});
	}
}

void ScriptDialog::Show(QWidget *parent, QString const &title) {
	if (!qApp || QThread::currentThread() == qApp->thread())
		ShowOnGui(parent, title);
	else
		QMetaObject::invokeMethod(qApp, [&] { ShowOnGui(parent, title); }, Qt::BlockingQueuedConnection);
}

QLayout *ScriptDialog::CreateGrid() {
	// LuaDialog::CreateWindow: the controls on a grid with gaps of 4, every control at least as big as
	// wxGridBagSizer's empty cells (10 by 20) times the columns and rows it spans, as scripts rely on
	auto *grid = new QGridLayout;
	grid->setSpacing(4);
	const QSize empty_cell(10, 20);
	transfer_from_window_.clear();

	for (auto &c : controls_) {
		QWidget *widget = nullptr;
		Qt::Alignment flags;   // wxEXPAND: the whole cell
		Control *control = &c;
		switch (c.kind) {
		case Control::Label: {
			auto *label = new QLabel(QString::fromStdString(c.label));
			label->setTextFormat(Qt::PlainText);
			widget = label;
			flags = Qt::AlignVCenter | Qt::AlignLeft;
			break;
		}
		case Control::Edit: {
			auto *edit = new QLineEdit(QString::fromStdString(c.text));
			transfer_from_window_.push_back([edit, control] { control->text = edit->text().toStdString(); });
			widget = edit;
			break;
		}
		case Control::Textbox: {
			auto *edit = new QPlainTextEdit(QString::fromStdString(c.text));
			edit->setMinimumHeight(30);
			transfer_from_window_.push_back([edit, control] { control->text = edit->toPlainText().toStdString(); });
			widget = edit;
			break;
		}
		case Control::IntEdit: {
			auto *spin = new QSpinBox;
			spin->setRange(c.int_min, c.int_max);
			spin->setValue(c.int_value);
			transfer_from_window_.push_back([spin, control] { control->int_value = spin->value(); });
			widget = spin;
			break;
		}
		case Control::FloatEdit: {
			if (c.step > 0) {
				auto *spin = new QDoubleSpinBox;
				// wxSpinCtrlDouble shows as many decimals as the step has
				int digits = 0;
				for (double inc = c.step; digits < 20 && std::abs(inc - std::round(inc)) > 1e-9; inc *= 10) ++digits;
				spin->setDecimals(digits);
				spin->setRange(c.double_min, c.double_max);
				spin->setSingleStep(c.step);
				spin->setValue(c.double_value);
				transfer_from_window_.push_back([spin, control] { control->double_value = spin->value(); });
				widget = spin;
			}
			else {
				auto *edit = new QLineEdit(DoubleText(c.double_value));
				edit->setValidator(new DoubleValidator(c.double_min, c.double_max, edit));
				transfer_from_window_.push_back([edit, control] {
					std::string str = edit->text().replace(DecimalSeparator(), '.').toStdString();
					agi::util::try_parse(str, &control->double_value);
				});
				widget = edit;
			}
			break;
		}
		case Control::Dropdown: {
			auto *combo = new QComboBox;
			for (auto const &item : c.items) combo->addItem(QString::fromStdString(item));
			combo->setCurrentIndex(combo->findText(QString::fromStdString(c.text)));
			transfer_from_window_.push_back([combo, control] {
				if (combo->currentIndex() >= 0) control->text = combo->currentText().toStdString();
			});
			widget = combo;
			break;
		}
		case Control::Checkbox: {
			auto *check = new QCheckBox(QString::fromStdString(c.label));
			check->setChecked(c.bool_value);
			transfer_from_window_.push_back([check, control] { control->bool_value = check->isChecked(); });
			widget = check;
			break;
		}
		case Control::Color:
		case Control::ColorAlpha: {
			// Aegisub's ColourButton: a swatch of 50 by 10 pixels a column and a row
			auto *button = new ColorButton(c.color, nullptr, c.kind == Control::ColorAlpha);
			button->setMinimumSize(50 * c.width + 6, 10 * c.height + 6);
			button->setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);
			transfer_from_window_.push_back([button, control] { control->color = button->color(); });
			widget = button;
			break;
		}
		}

		if (c.kind != Control::Label) widget->setToolTip(QString::fromStdString(c.hint));
		// GetEffectiveMinSize: the control's best size, or the minimum Aegisub gives it (the textbox's 0 by 30)
		const QSize minsize = c.kind == Control::Textbox ? QSize(0, 30) : widget->sizeHint().expandedTo(widget->minimumSize());
		widget->setMinimumSize(std::max(minsize.width(), empty_cell.width() * c.width),
		                       std::max(minsize.height(), empty_cell.height() * c.height));
		grid->addWidget(widget, c.y, c.x, c.height, c.width, flags);
	}
	return grid;
}

QWidget *ScriptDialog::CreateWindow(QWidget *parent) {
	auto *window = new QWidget(parent);
	auto *layout = new QVBoxLayout(window);
	layout->setContentsMargins(0, 0, 0, 0);
	layout->addLayout(CreateGrid());
	return window;
}

void ScriptDialog::TransferFromWindow() {
	for (auto const &transfer : transfer_from_window_) transfer();
}

void ScriptDialog::ShowOnGui(QWidget *parent, QString const &title) {
	// ProgressSink::ShowDialog: a dialog with the run's title over the progress window, and the
	// contents 5 pixels in from its edges
	Dialog w(parent);
	w.setWindowTitle(title);
	auto *s = new QVBoxLayout(&w);
	s->setContentsMargins(5, 5, 5, 5);
	s->setSpacing(0);

	s->addLayout(CreateGrid());

	if (use_buttons_) {
		if (buttons_.empty()) {
			buttons_.emplace_back(Ok, "");
			buttons_.emplace_back(Cancel, "");
		}

		QPointer<QPushButton> escape_button;   // SetEscapeId: what Escape and the window's close press
		QPointer<QPushButton> cancel_button;
		QPointer<QPushButton> default_button;   // SetDefault: what Enter presses
		auto make_button = [&](QPushButton *button, int id, int button_pushed) {
			QObject::connect(button, &QPushButton::clicked, &w, [&w, this, button_pushed] {
				this->button_pushed_ = button_pushed;
				TransferFromWindow();
				w.done(0);
			});
			button->setAutoDefault(false);
			if (id == Ok || id == Yes || id == Save)
				default_button = button;
			if (id == Close || id == No)
				escape_button = button;
			if (id == Cancel)
				cancel_button = button;
		};

		const bool all_known = std::none_of(buttons_.begin(), buttons_.end(), [](auto const &b) { return b.first == None; });
		if (all_known) {
			// wxStdDialogButtonSizer: the buttons in the platform's order
			auto *bs = new QDialogButtonBox;
			for (size_t i = 0; i < buttons_.size(); ++i) {
				auto const &[id, label] = buttons_[i];
				static const QDialogButtonBox::StandardButton standard[] = {
					QDialogButtonBox::Ok, QDialogButtonBox::Yes, QDialogButtonBox::Save, QDialogButtonBox::Apply,
					QDialogButtonBox::Close, QDialogButtonBox::No, QDialogButtonBox::Cancel, QDialogButtonBox::Help,
					QDialogButtonBox::Help,
				};
				QPushButton *button = bs->addButton(standard[id]);
				if (!label.empty()) button->setText(QString::fromStdString(label));
				make_button(button, id, int(i));
			}
			s->addSpacing(5);   // wxBOTTOM, 5 under the controls
			s->addWidget(bs);
		}
		else {
			// a plain row, in the script's order
			auto *bs = new QHBoxLayout;
			for (size_t i = 0; i < buttons_.size(); ++i) {
				auto *button = new QPushButton(QString::fromStdString(buttons_[i].second));
				bs->addWidget(button);
				make_button(button, buttons_[i].first, int(i));
			}
			bs->addStretch(1);
			s->addSpacing(5);
			s->addLayout(bs);
		}

		w.escape_button = escape_button ? escape_button : cancel_button;
		// a button is only its dialog's default once it is in the dialog
		if (default_button) default_button->setDefault(true);
	}

	// SetSizerAndFit: as big as the controls' minimum sizes and no more, and wxDialog's default style
	// cannot be resized
	s->activate();
	w.setFixedSize(s->totalMinimumSize());

	if (auto &observer = DialogObserver()) observer(&w);
	w.exec();
}

int ScriptDialog::LuaReadBack(lua_State *L) {
	// First read back which button was pressed, if any
	if (use_buttons_) {
		if (button_pushed_ == -1 || buttons_[button_pushed_].first == Cancel)
			lua_pushboolean(L, false);
		else
			lua_pushstring(L, buttons_[button_pushed_].second.c_str());
	}

	// Then read controls back
	lua_createtable(L, 0, controls_.size());
	for (auto const &control : controls_) {
		control.LuaReadBack(L);
		lua_setfield(L, -2, control.name.c_str());
	}

	return use_buttons_ ? 2 : 1;
}

std::string ScriptDialog::Serialise() const {
	std::string res;

	// Format into "name1:value1|name2:value2|name3:value3"
	for (auto const &control : controls_) {
		if (control.CanSerialiseValue()) {
			if (!res.empty())
				res += "|";
			agi::AppendStr(res, agi::ass::inline_string_encode(control.name), ":", control.SerialiseValue());
		}
	}

	return res;
}

void ScriptDialog::Unserialise(const std::string &serialised) {
	for (auto tok : agi::Split(serialised, '|')) {
		auto pos = tok.find(':');
		if (pos == tok.npos) continue;

		std::string name = agi::ass::inline_string_decode(tok.substr(0, pos));

		// Hand value to all controls matching name
		for (auto &control : controls_) {
			if (control.name == name && control.CanSerialiseValue())
				control.UnserialiseValue(tok.substr(pos + 1));
		}
	}
}

void SetScriptDialogObserver(std::function<void(QDialog *)> observer) { DialogObserver() = std::move(observer); }

}
