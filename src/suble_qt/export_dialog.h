// Export dialog (Aegisub dialog_export.cpp layout): output format, filters, text encoding.
#pragma once
#include <QDialog>
#include <QString>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "suble/export.h"

class QComboBox;
class QGroupBox;
class QListWidget;
class QVBoxLayout;
class QPlainTextEdit;
class QPushButton;

namespace suble_qt {

class ExportDialog : public QDialog {
public:
	/// The Automation scripts' filters, listed beside Suble's own (Aegisub's export filter chain)
	struct ScriptFilters {
		std::vector<suble::ExportFilterInfo> filters;
		/// A filter's settings panel, made in the given parent; null for a filter with none
		std::function<QWidget *(std::string const &name, QWidget *parent)> settings;
	};

	/// `filters` is Aegisub's "a|b" list of selected filters, `encoding` the pretty name ("" = UTF-8).
	ExportDialog(std::string const& filters, std::string const& encoding, suble::ExportFormat format, QWidget *parent = nullptr,
	             ScriptFilters const &scripts = {});

	suble::ExportFormat Format() const;
	std::string Encoding() const;
	/// Names of the checked filters, in list order.
	std::vector<std::string> SelectedFilters() const;
	/// The same as "a|b" (what Aegisub stores in Export Filters).
	std::string SelectedFiltersText() const;

	QComboBox *formatBox() const { return format_; }
	QComboBox *encodingBox() const { return encoding_; }
	QListWidget *filterList() const { return filters_; }
	QPlainTextEdit *descriptionBox() const { return description_; }
	QPushButton *moveUpButton() const { return up_; }
	QPushButton *moveDownButton() const { return down_; }
	QPushButton *selectAllButton() const { return all_; }
	QPushButton *selectNoneButton() const { return none_; }
	/// The box with a filter's settings, beside the list (Aegisub's DrawSettings); null when it has none
	QGroupBox *settingsBox(std::string const &name) const;

private:
	void Swap(int row, int select_dir);
	void SetAll(bool checked);
	void RefreshFormat();
	void ShowDescription();
	void RefreshOptions();

	std::vector<suble::ExportFilterInfo> info_;
	QComboBox *format_ = nullptr;
	QComboBox *encoding_ = nullptr;
	QListWidget *filters_ = nullptr;
	QPlainTextEdit *description_ = nullptr;
	QWidget *options_ = nullptr;
	std::map<std::string, QGroupBox *> settings_;
	QPushButton *up_ = nullptr, *down_ = nullptr, *all_ = nullptr, *none_ = nullptr;
};

}
