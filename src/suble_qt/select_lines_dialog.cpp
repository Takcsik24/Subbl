#include "select_lines_dialog.h"

#include "icons.h"

#include "i18n.h"

#include "suble/document.h"

#include "ass_dialogue.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QSettings>
#include <QVBoxLayout>

#include <algorithm>
#include <set>

namespace suble_qt {

namespace {
/// Aegisub's three match modes, in its own order.
enum Mode { Exact = 0, Contains, Regex };
/// and its four actions
enum Action { Set = 0, Add, Subtract, Intersect };
}

SelectLinesDialog::SelectLinesDialog(suble::Document &doc, QWidget *parent)
    : QDialog(parent), doc_(doc) {
	setWindowTitle(T("Select"));
	setWindowIcon(Icon("select_lines_button"));   // as Aegisub's dialog_selection.cpp: SetIcons(GETICONS(select_lines_button))
	setObjectName("selectLinesDialog");
	QSettings settings;

	auto *rows = new QVBoxLayout(this);

	auto *match_box = new QGroupBox(T("Match"));
	auto *match_rows = new QVBoxLayout(match_box);
	auto *conditions = new QHBoxLayout;
	matches_ = new QRadioButton(T("&Matches"));
	matches_->setObjectName("selectMatches");
	does_not_match_ = new QRadioButton(T("&Doesn't Match"));
	does_not_match_->setObjectName("selectDoesNotMatch");
	match_case_ = new QCheckBox(T("Match c&ase"));
	match_case_->setObjectName("selectMatchCase");
	conditions->addWidget(matches_);
	conditions->addWidget(does_not_match_);
	conditions->addWidget(match_case_);
	conditions->addStretch(1);
	match_rows->addLayout(conditions);
	text_ = new QLineEdit(settings.value("tool/select_lines/text").toString());
	text_->setObjectName("selectText");
	match_rows->addWidget(text_);
	rows->addWidget(match_box);

	auto *mode_box = new QGroupBox(T("Mode"));
	auto *mode_rows = new QVBoxLayout(mode_box);
	mode_ = new QComboBox;
	mode_->setObjectName("selectMode");
	for (const char *name : {"Exact match", "Contains", "Regular Expression match"})
		mode_->addItem(T(name));
	mode_rows->addWidget(mode_);
	rows->addWidget(mode_box);

	auto *field_box = new QGroupBox(T("In Field"));
	auto *field_rows = new QVBoxLayout(field_box);
	field_ = new QComboBox;
	field_->setObjectName("selectField");
	for (const char *name : {"Text", "Style", "Actor", "Effect"}) field_->addItem(T(name));
	field_rows->addWidget(field_);
	rows->addWidget(field_box);

	auto *kind_box = new QGroupBox(T("Match dialogues/comments"));
	auto *kinds = new QHBoxLayout(kind_box);
	dialogues_ = new QCheckBox(T("D&ialogues"));
	dialogues_->setObjectName("selectDialogues");
	comments_ = new QCheckBox(T("Comme&nts"));
	comments_->setObjectName("selectComments");
	kinds->addWidget(dialogues_);
	kinds->addWidget(comments_);
	kinds->addStretch(1);
	rows->addWidget(kind_box);

	auto *action_box = new QGroupBox(T("Action"));
	auto *action_rows = new QVBoxLayout(action_box);
	action_ = new QComboBox;
	action_->setObjectName("selectAction");
	for (const char *name :
	     {"Set selection", "Add to selection", "Subtract from selection", "Intersect with selection"})
		action_->addItem(T(name));
	action_rows->addWidget(action_);
	rows->addWidget(action_box);

	auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel |
	                                     QDialogButtonBox::Apply);
	buttons->setObjectName("selectButtons");
	rows->addWidget(buttons);

	// what it was left on last time, as Aegisub keeps it in its own options
	field_->setCurrentIndex(settings.value("tool/select_lines/field", 0).toInt());
	action_->setCurrentIndex(settings.value("tool/select_lines/action", 0).toInt());
	mode_->setCurrentIndex(settings.value("tool/select_lines/mode", Contains).toInt());
	match_case_->setChecked(settings.value("tool/select_lines/match/case", false).toBool());
	dialogues_->setChecked(settings.value("tool/select_lines/match/dialogue", true).toBool());
	comments_->setChecked(settings.value("tool/select_lines/match/comment", false).toBool());
	does_not_match_->setChecked(settings.value("tool/select_lines/condition", 0).toInt() != 0);
	matches_->setChecked(!does_not_match_->isChecked());

	// one of the two kinds of line always stays ticked, as Aegisub's checkboxes do
	connect(dialogues_, &QCheckBox::toggled, this, [this](bool on) {
		if (!on) comments_->setChecked(true);
	});
	connect(comments_, &QCheckBox::toggled, this, [this](bool on) {
		if (!on) dialogues_->setChecked(true);
	});

	connect(buttons, &QDialogButtonBox::accepted, this, [this] {
		if (Apply() >= 0) accept();
	});
	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
	connect(buttons->button(QDialogButtonBox::Apply), &QPushButton::clicked, this, [this] { Apply(); });
	text_->setFocus();
}

void SelectLinesDialog::Save() const {
	QSettings settings;
	settings.setValue("tool/select_lines/text", text_->text());
	settings.setValue("tool/select_lines/condition", does_not_match_->isChecked() ? 1 : 0);
	settings.setValue("tool/select_lines/field", field_->currentIndex());
	settings.setValue("tool/select_lines/action", action_->currentIndex());
	settings.setValue("tool/select_lines/mode", mode_->currentIndex());
	settings.setValue("tool/select_lines/match/case", match_case_->isChecked());
	settings.setValue("tool/select_lines/match/dialogue", dialogues_->isChecked());
	settings.setValue("tool/select_lines/match/comment", comments_->isChecked());
}

int SelectLinesDialog::Apply() {
	Save();

	suble::SearchReplaceSettings settings;
	settings.find = text_->text().toStdString();
	settings.field = suble::SearchReplaceSettings::Field(field_->currentIndex());
	settings.match_case = match_case_->isChecked();
	settings.use_regex = mode_->currentIndex() == Regex;
	settings.exact_match = mode_->currentIndex() == Exact;

	const bool invert = does_not_match_->isChecked();
	const bool want_dialogue = dialogues_->isChecked(), want_comments = comments_->isChecked();

	std::set<int> matched;
	try {
		for (int row = 0, count = doc_.LineCount(); row < count; ++row) {
			AssDialogue const *line = doc_.Line(row);
			if (!line) continue;
			if (line->Comment && !want_comments) continue;
			if (!line->Comment && !want_dialogue) continue;
			if (invert != suble::Matches(*line, settings)) matched.insert(row);
		}
	} catch (std::exception const &) {
		return -1;   // a regular expression that does not read; Aegisub says nothing either
	}

	const std::vector<int> before = doc_.Selection();
	std::set<int> result;
	switch (action_->currentIndex()) {
	case Set: result = matched; break;
	case Add:
		result = matched;
		result.insert(before.begin(), before.end());
		break;
	case Subtract:
		result.insert(before.begin(), before.end());
		for (int row : matched) result.erase(row);
		break;
	case Intersect:
		for (int row : before)
			if (matched.count(row)) result.insert(row);
		break;
	}

	if (!result.empty()) {
		const std::vector<int> rows(result.begin(), result.end());
		const int active = doc_.ActiveRow();
		doc_.SetSelection(rows, result.count(active) ? active : rows.front());
	}
	return int(result.size());
}

}
