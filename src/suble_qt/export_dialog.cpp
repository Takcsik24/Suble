#include "export_dialog.h"

#include "icons.h"

#include "i18n.h"

#include <algorithm>
#include <sstream>

#include <QComboBox>
#include <QDialogButtonBox>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>

namespace suble_qt {

ExportDialog::ExportDialog(std::string const& filters, std::string const& encoding, suble::ExportFormat format, QWidget *parent,
                           ScriptFilters const &scripts)
: QDialog(parent), info_(suble::ExportFilters()) {
	// Aegisub's chain: its own filters registered first, then the scripts' as they loaded
	info_.insert(info_.end(), scripts.filters.begin(), scripts.filters.end());
	setWindowTitle(T("Export"));
	setWindowIcon(Icon("export_menu"));   // as Aegisub's dialog_export.cpp: SetIcons(GETICONS(export_menu))
	setObjectName("exportDialog");

	auto *box = new QGroupBox(T("Filters"));
	auto *col = new QVBoxLayout(box);

	// Output format first (as in the wx dialog); TXT skips the filters, the encoding still applies.
	format_ = new QComboBox;
	format_->setObjectName("exportFormat");
	format_->addItem(T("ASS (Advanced SubStation Alpha)"));
	format_->addItem(T("TXT (bubble text, one line per bubble)"));
	format_->setCurrentIndex(format == suble::ExportFormat::Txt ? 1 : 0);
	auto *format_row = new QHBoxLayout;
	format_row->addWidget(new QLabel(T("Output format:")));
	format_row->addWidget(format_, 1);
	col->addLayout(format_row);

	// Aegisub lists the filters sorted by priority (highest first); the stored selection is checked.
	std::stable_sort(info_.begin(), info_.end(), [](auto const& a, auto const& b) { return a.priority > b.priority; });
	filters_ = new QListWidget;
	filters_->setObjectName("exportFilters");
	std::vector<std::string> chosen;
	{
		std::istringstream in(filters);
		std::string token;
		while (std::getline(in, token, '|')) chosen.push_back(token);
	}
	for (auto const& f : info_) {
		auto *item = new QListWidgetItem(QString::fromStdString(f.name), filters_);
		Qt::ItemFlags flags = Qt::ItemIsUserCheckable | Qt::ItemIsSelectable;
		if (f.available) flags |= Qt::ItemIsEnabled;
		item->setFlags(flags);
		const bool on = std::find(chosen.begin(), chosen.end(), f.name) != chosen.end();
		item->setCheckState(on && f.available ? Qt::Checked : Qt::Unchecked);
	}
	filters_->setMinimumHeight(100);
	col->addWidget(filters_, 1);

	up_ = new QPushButton(T("Move &Up"));
	down_ = new QPushButton(T("Move &Down"));
	all_ = new QPushButton(T("Select &All"));
	none_ = new QPushButton(T("Select &None"));
	up_->setObjectName("exportUp");
	down_->setObjectName("exportDown");
	all_->setObjectName("exportAll");
	none_->setObjectName("exportNone");
	auto *buttons = new QHBoxLayout;
	for (auto *b : {up_, down_, all_, none_}) buttons->addWidget(b);
	col->addLayout(buttons);

	description_ = new QPlainTextEdit;
	description_->setObjectName("exportDescription");
	description_->setReadOnly(true);
	description_->setFixedHeight(60);
	col->addWidget(description_);

	encoding_ = new QComboBox;
	encoding_->setObjectName("exportEncoding");
	for (auto const& name : suble::ExportEncodings()) encoding_->addItem(QString::fromStdString(name));
	int index = encoding_->findText(QString::fromStdString(encoding));
	if (index < 0) index = encoding_->findText(QString::fromUtf8(suble::kDefaultExportEncoding));
	encoding_->setCurrentIndex(std::max(0, index));
	auto *encoding_row = new QHBoxLayout;
	encoding_row->addWidget(new QLabel(T("Text encoding:")));
	encoding_row->addWidget(encoding_, 1);
	col->addLayout(encoding_row);

	auto *buttonbox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
	buttonbox->button(QDialogButtonBox::Ok)->setText(T("Export..."));
	connect(buttonbox, &QDialogButtonBox::accepted, this, &QDialog::accept);
	connect(buttonbox, &QDialogButtonBox::rejected, this, &QDialog::reject);

	// AssExporter::DrawSettings: beside the filters, a box with each filter's settings, shown while it
	// is checked
	options_ = new QWidget;
	auto *opt_sizer = new QVBoxLayout(options_);
	opt_sizer->setContentsMargins(0, 0, 0, 0);
	if (scripts.settings) {
		for (auto const &f : info_) {
			auto *settings = new QGroupBox(QString::fromStdString(f.name));
			if (QWidget *window = scripts.settings(f.name, settings)) {
				auto *layout = new QVBoxLayout(settings);
				layout->addWidget(window);
				opt_sizer->addWidget(settings);
				settings->hide();
				settings_[f.name] = settings;
			}
			else {
				delete settings;
			}
		}
	}
	opt_sizer->addStretch(1);

	auto *horz_sizer = new QHBoxLayout;
	horz_sizer->addWidget(box);
	horz_sizer->addWidget(options_, 1);
	auto *main = new QVBoxLayout(this);
	main->addLayout(horz_sizer, 1);
	main->addWidget(buttonbox);
	main->setSizeConstraint(QLayout::SetFixedSize);   // Fit, again whenever a box comes or goes

	connect(up_, &QPushButton::clicked, this, [this] { Swap(filters_->currentRow() - 1, 0); });
	connect(down_, &QPushButton::clicked, this, [this] { Swap(filters_->currentRow(), 1); });
	connect(all_, &QPushButton::clicked, this, [this] { SetAll(true); });
	connect(none_, &QPushButton::clicked, this, [this] { SetAll(false); });
	connect(filters_, &QListWidget::currentRowChanged, this, [this](int) { ShowDescription(); });
	connect(filters_, &QListWidget::itemChanged, this, [this](QListWidgetItem *) { RefreshOptions(); });
	connect(format_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) { RefreshFormat(); });
	if (filters_->count() > 0) filters_->setCurrentRow(0);
	RefreshFormat();
}

suble::ExportFormat ExportDialog::Format() const {
	return format_->currentIndex() == 1 ? suble::ExportFormat::Txt : suble::ExportFormat::Ass;
}

std::string ExportDialog::Encoding() const { return encoding_->currentText().toStdString(); }

std::vector<std::string> ExportDialog::SelectedFilters() const {
	std::vector<std::string> out;
	for (int i = 0; i < filters_->count(); ++i)
		if (filters_->item(i)->checkState() == Qt::Checked) out.push_back(filters_->item(i)->text().toStdString());
	return out;
}

std::string ExportDialog::SelectedFiltersText() const {
	std::string out;
	for (auto const& name : SelectedFilters()) {
		if (!out.empty()) out += "|";
		out += name;
	}
	return out;
}

void ExportDialog::Swap(int row, int select_dir) {
	if (row < 0 || row + 1 >= filters_->count()) return;
	auto *upper = filters_->takeItem(row);
	filters_->insertItem(row + 1, upper);
	filters_->setCurrentRow(row + select_dir);
	// Keep the info list in the same order so descriptions follow the items.
	std::swap(info_[row], info_[row + 1]);
	ShowDescription();
}

void ExportDialog::SetAll(bool checked) {
	for (int i = 0; i < filters_->count(); ++i) {
		auto *item = filters_->item(i);
		if (item->flags() & Qt::ItemIsEnabled) item->setCheckState(checked ? Qt::Checked : Qt::Unchecked);
	}
}

void ExportDialog::RefreshFormat() {
	const bool filters = Format() == suble::ExportFormat::Ass;
	for (QWidget *w : {static_cast<QWidget *>(filters_), static_cast<QWidget *>(up_), static_cast<QWidget *>(down_),
	                   static_cast<QWidget *>(all_), static_cast<QWidget *>(none_), static_cast<QWidget *>(description_)})
		w->setEnabled(filters);
	options_->setVisible(filters);   // opt_sizer->ShowItems(filters_apply)
	if (filters) RefreshOptions();
}

void ExportDialog::RefreshOptions() {
	for (int i = 0; i < filters_->count(); ++i) {
		auto it = settings_.find(filters_->item(i)->text().toStdString());
		if (it != settings_.end()) it->second->setVisible(filters_->item(i)->checkState() == Qt::Checked);
	}
}

QGroupBox *ExportDialog::settingsBox(std::string const &name) const {
	auto it = settings_.find(name);
	return it == settings_.end() ? nullptr : it->second;
}

void ExportDialog::ShowDescription() {
	const int row = filters_->currentRow();
	if (row < 0 || row >= static_cast<int>(info_.size())) { description_->clear(); return; }
	description_->setPlainText(QString::fromStdString(info_[row].description));
}

}
