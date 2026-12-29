#pragma once

// Options > Hotkeys, Aegisub's Interface_Hotkeys page (preferences.cpp) with its HotkeyDataViewModel
// (hotkey_data_view_model.cpp): the hotkey file's contexts, each with its keys and their commands, a
// search over them, and New, Edit and Delete. What it holds goes to the hotkey file on Apply.

#include <QIcon>
#include <QWidget>

#include <functional>
#include <string>

class QLineEdit;
class QTreeWidget;
class QTreeWidgetItem;

namespace suble_qt {

class HotkeysPage : public QWidget {
public:
	explicit HotkeysPage(QWidget *parent = nullptr);

	/// The commands the Command column offers as it is typed in, what each does for the Description
	/// column (or why a name is not a command), and the picture each wears.
	void SetCommands(QStringList const &commands, std::function<QString(std::string const &)> describe,
	                 std::function<QIcon(std::string const &)> icon = {});

	/// Aegisub's HotkeyDataViewModel::Apply: the keys as the page has them become the hotkey file's,
	/// if anything was changed.
	void Apply();

	QTreeWidget *tree() const { return tree_; }
	QLineEdit *search() const { return search_; }
	/// Aegisub's New button: a new key under the picked context (or the picked key's), edited at once.
	QTreeWidgetItem *New();
	/// Aegisub's Edit button: edit the picked key's keys.
	void Edit();
	/// Aegisub's Delete button: the picked key goes.
	void Delete();

private:
	void Fill();
	void Describe(QTreeWidgetItem *item);
	void SetFilter(QString const &filter);
	QTreeWidget *tree_;
	QLineEdit *search_;
	QStringList commands_;
	std::function<QString(std::string const &)> describe_;
	std::function<QIcon(std::string const &)> icon_;
	bool changed_ = false;
	bool filling_ = false;
};

}
