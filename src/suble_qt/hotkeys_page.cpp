#include "hotkeys_page.h"

#include "hotkeys.h"
#include "i18n.h"
#include "icons.h"

#include <libaegisub/hotkey.h>

#include <QCompleter>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeyEvent>
#include <QPixmap>
#include <QLineEdit>
#include <QPushButton>
#include <QStyledItemDelegate>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <map>
#include <vector>

namespace suble_qt {
namespace {

constexpr int kContextRole = Qt::UserRole + 1;

/// Aegisub's HotkeyRenderer editor: every key pressed, Tab, Enter and Escape too, becomes the text
/// (keypress_to_str), so a key is set by pressing it. The edit ends when the focus goes elsewhere.
class KeyEdit final : public QLineEdit {
public:
	using QLineEdit::QLineEdit;

protected:
	bool event(QEvent *event) override {
		if (event->type() == QEvent::ShortcutOverride) {
			event->accept();
			return true;
		}
		if (event->type() == QEvent::KeyPress) {
			setText(QString::fromStdString(hotkeys::KeypressToStr(*static_cast<QKeyEvent *>(event))));
			return true;
		}
		return QLineEdit::event(event);
	}
};

/// The Hotkey column takes a key as it is pressed; the Command column is typed in with the command
/// names offered as it goes (Aegisub's CommandRenderer, a text box with AutoComplete); the
/// Description column is not edited.
class Delegate final : public QStyledItemDelegate {
public:
	Delegate(QStringList const *commands, QObject *parent) : QStyledItemDelegate(parent), commands_(commands) {}

	QWidget *createEditor(QWidget *parent, QStyleOptionViewItem const &option, QModelIndex const &index) const override {
		if (index.column() == 0) {
			auto *edit = new KeyEdit(parent);
			edit->setObjectName("hotkeyKeyEdit");
			return edit;
		}
		if (index.column() == 1) {
			auto *edit = new QLineEdit(parent);
			edit->setObjectName("hotkeyCommandEdit");
			auto *completer = new QCompleter(*commands_, edit);
			completer->setCaseSensitivity(Qt::CaseInsensitive);
			edit->setCompleter(completer);
			return edit;
		}
		return nullptr;
		Q_UNUSED(option);
	}

	void setEditorData(QWidget *editor, QModelIndex const &index) const override {
		QStyledItemDelegate::setEditorData(editor, index);
		if (auto *edit = qobject_cast<QLineEdit *>(editor)) {
			edit->end(false);
			edit->selectAll();
		}
	}

protected:
	bool eventFilter(QObject *object, QEvent *event) override {
		// the key editor wants every key, including the ones the view would end the edit with
		if (dynamic_cast<KeyEdit *>(object) &&
		    (event->type() == QEvent::KeyPress || event->type() == QEvent::ShortcutOverride))
			return false;
		return QStyledItemDelegate::eventFilter(object, event);
	}

private:
	QStringList const *commands_;
};

}

HotkeysPage::HotkeysPage(QWidget *parent) : QWidget(parent) {
	setObjectName("hotkeysPage");
	search_ = new QLineEdit;
	search_->setObjectName("hotkeySearch");
	search_->setPlaceholderText(T("Search"));
	search_->setClearButtonEnabled(true);   // wxSearchCtrl's cancel button
	auto *new_button = new QPushButton(T("&New"));
	new_button->setObjectName("hotkeyNew");
	auto *edit_button = new QPushButton(T("&Edit"));
	edit_button->setObjectName("hotkeyEdit");
	auto *delete_button = new QPushButton(T("&Delete"));
	delete_button->setObjectName("hotkeyDelete");
	for (QPushButton *button : {new_button, edit_button, delete_button}) button->setAutoDefault(false);

	tree_ = new QTreeWidget;
	tree_->setObjectName("hotkeyList");
	tree_->setColumnCount(3);
	tree_->setHeaderLabels({T("Hotkey"), T("Command"), T("Description")});
	tree_->setColumnWidth(0, 125);
	tree_->setColumnWidth(1, 250);
	tree_->setColumnWidth(2, 300);
	tree_->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed);
	tree_->setItemDelegate(new Delegate(&commands_, tree_));
	tree_->setUniformRowHeights(true);
	// wxCOL_SORTABLE: a click on a column's head sorts by it, the other way on the next click
	tree_->header()->setSectionsClickable(true);
	connect(tree_->header(), &QHeaderView::sectionClicked, this, [this](int column) {
		QHeaderView *header = tree_->header();
		const bool again = header->isSortIndicatorShown() && header->sortIndicatorSection() == column;
		const Qt::SortOrder order = again && header->sortIndicatorOrder() == Qt::AscendingOrder
		                                ? Qt::DescendingOrder : Qt::AscendingOrder;
		header->setSortIndicatorShown(true);
		header->setSortIndicator(column, order);
		tree_->sortItems(column, order);
	});

	connect(new_button, &QPushButton::clicked, this, [this] { New(); });
	connect(edit_button, &QPushButton::clicked, this, [this] { Edit(); });
	connect(delete_button, &QPushButton::clicked, this, [this] { Delete(); });
	connect(search_, &QLineEdit::textChanged, this, [this](QString const &text) { SetFilter(text); });
	connect(tree_, &QTreeWidget::itemChanged, this, [this](QTreeWidgetItem *item, int column) {
		if (filling_) return;
		changed_ = true;
		if (column == 1) Describe(item);
	});

	auto *buttons = new QHBoxLayout;
	buttons->addWidget(search_, 1);
	buttons->addWidget(new_button);
	buttons->addWidget(edit_button);
	buttons->addWidget(delete_button);
	auto *layout = new QVBoxLayout(this);
	layout->addLayout(buttons);
	layout->addWidget(tree_, 1);

	Fill();
}

void HotkeysPage::Fill() {
	// HotkeyModelRoot: a category for each context, in the order of their names, holding its keys in
	// the order of their commands' names
	std::map<std::string, std::vector<agi::hotkey::Combo>> contexts;
	for (auto const &entry : hotkeys::Inst().GetHotkeyMap()) contexts[std::string(entry.second.Context())].push_back(entry.second);

	filling_ = true;
	tree_->clear();
	for (auto const &context : contexts) {
		auto *category = new QTreeWidgetItem(tree_, {T(context.first.c_str())});
		category->setData(0, kContextRole, QString::fromStdString(context.first));
		category->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
		category->setFirstColumnSpanned(true);
		for (auto const &combo : context.second) {
			auto *item = new QTreeWidgetItem(category, {QString::fromUtf8(combo.Str().data(), int(combo.Str().size())),
			                                            QString::fromUtf8(combo.CmdName().data(), int(combo.CmdName().size()))});
			item->setFlags(item->flags() | Qt::ItemIsEditable);
			Describe(item);
		}
	}
	filling_ = false;
	changed_ = false;
}

void HotkeysPage::SetCommands(QStringList const &commands, std::function<QString(std::string const &)> describe,
                              std::function<QIcon(std::string const &)> icon) {
	commands_ = commands;
	describe_ = std::move(describe);
	icon_ = std::move(icon);
	filling_ = true;
	for (int i = 0; i < tree_->topLevelItemCount(); ++i) {
		QTreeWidgetItem *category = tree_->topLevelItem(i);
		for (int j = 0; j < category->childCount(); ++j) Describe(category->child(j));
	}
	filling_ = false;
}

void HotkeysPage::Describe(QTreeWidgetItem *item) {
	if (!item->parent()) return;
	const bool was_filling = filling_;
	filling_ = true;
	const std::string command = item->text(1).toStdString();
	// HotkeyModelCombo::GetValue: the command wears its icon, and the description is its help
	QIcon icon = icon_ ? icon_(command) : QIcon();
	if (icon.isNull())
		if (const char *name = MenuIcon(item->text(1))) icon = Icon(name);
	// a command without one keeps its name in line with the others', as CommandRenderer draws them
	if (icon.isNull()) {
		QPixmap blank(16, 16);
		blank.fill(Qt::transparent);
		icon = QIcon(blank);
	}
	item->setIcon(1, icon);
	item->setText(2, describe_ ? describe_(command) : QString());
	filling_ = was_filling;
}

void HotkeysPage::SetFilter(QString const &filter) {
	// HotkeyModelCombo::IsVisible: the command's name or the key holds the text, in any case
	const QString wanted = filter.toLower();
	for (int i = 0; i < tree_->topLevelItemCount(); ++i) {
		QTreeWidgetItem *category = tree_->topLevelItem(i);
		for (int j = 0; j < category->childCount(); ++j) {
			QTreeWidgetItem *item = category->child(j);
			item->setHidden(!item->text(1).toLower().contains(wanted) && !item->text(0).toLower().contains(wanted));
		}
		if (!wanted.isEmpty()) category->setExpanded(true);
	}
}

QTreeWidgetItem *HotkeysPage::New() {
	QTreeWidgetItem *picked = tree_->currentItem();
	if (!picked) return nullptr;
	QTreeWidgetItem *category = picked->parent() ? picked->parent() : picked;
	category->setExpanded(true);
	auto *item = new QTreeWidgetItem(category);
	item->setFlags(item->flags() | Qt::ItemIsEditable);
	changed_ = true;
	tree_->setCurrentItem(item);
	tree_->scrollToItem(item);
	tree_->editItem(item, 0);
	return item;
}

void HotkeysPage::Edit() {
	QTreeWidgetItem *picked = tree_->currentItem();
	if (picked && picked->parent()) tree_->editItem(picked, 0);
}

void HotkeysPage::Delete() {
	QTreeWidgetItem *picked = tree_->currentItem();
	if (!picked || !picked->parent()) return;
	delete picked;
	changed_ = true;
}

void HotkeysPage::Apply() {
	if (!changed_) return;
	agi::hotkey::Hotkey::HotkeyMap map;
	for (int i = 0; i < tree_->topLevelItemCount(); ++i) {
		QTreeWidgetItem *category = tree_->topLevelItem(i);
		const std::string context = category->data(0, kContextRole).toString().toStdString();
		for (int j = 0; j < category->childCount(); ++j) {
			QTreeWidgetItem *item = category->child(j);
			const std::string keys = item->text(0).toStdString();
			const std::string command = item->text(1).toStdString();
			// HotkeyModelCombo::Apply: a key left with neither keys nor a command is dropped
			if (!keys.empty() || !command.empty()) map.insert({command, agi::hotkey::Combo(context, command, keys)});
		}
	}
	hotkeys::Inst().SetHotkeyMap(std::move(map));
	changed_ = false;
}

}
