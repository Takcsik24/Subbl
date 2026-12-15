#include "search_dialog.h"

#include "i18n.h"

#include "subbl/document.h"

#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSettings>
#include <QVBoxLayout>

namespace subbl_qt {

namespace {

/// What was looked for last time, as Aegisub keeps its Find and Replace lists.
QStringList Recent(QString const &key) {
	return QSettings().value("tool/search_replace/recent/" + key).toStringList();
}

void Remember(QString const &key, QString const &value) {
	if (value.isEmpty()) return;
	QStringList list = Recent(key);
	list.removeAll(value);
	list.prepend(value);
	while (list.size() > 16) list.removeLast();
	QSettings().setValue("tool/search_replace/recent/" + key, list);
}

}

SearchDialog::SearchDialog(subbl::Document &doc, subbl::SearchReplaceEngine &engine,
                           bool with_replace, QWidget *parent)
    : QDialog(parent), doc_(doc), engine_(engine), with_replace_(with_replace) {
	setWindowTitle(with_replace ? T("Replace") : T("Find"));
	setObjectName(with_replace ? "replaceDialog" : "findDialog");
	QSettings settings;

	auto *across = new QHBoxLayout;
	auto *left = new QVBoxLayout;

	auto *fields = new QFormLayout;
	find_ = new QComboBox;
	find_->setObjectName("findText");
	find_->setEditable(true);
	find_->addItems(Recent("find"));
	find_->setCurrentText(Recent("find").value(0));
	find_->setMinimumWidth(300);
	fields->addRow(T("Find what:"), find_);
	if (with_replace) {
		replace_ = new QComboBox;
		replace_->setObjectName("replaceText");
		replace_->setEditable(true);
		replace_->addItems(Recent("replace"));
		replace_->setCurrentText(Recent("replace").value(0));
		fields->addRow(T("Replace with:"), replace_);
	}
	left->addLayout(fields);

	auto *options = new QVBoxLayout;
	auto check = [&](const char *label, const char *name, const char *key, bool fallback) {
		auto *box = new QCheckBox(T(label));
		box->setObjectName(name);
		box->setChecked(QSettings().value(key, fallback).toBool());
		options->addWidget(box);
		return box;
	};
	match_case_ = check("&Match case", "findMatchCase", "tool/search_replace/match_case", false);
	use_regex_ = check("&Use regular expressions", "findRegex", "tool/search_replace/regexp", false);
	skip_comments_ =
	    check("&Skip Comments", "findSkipComments", "tool/search_replace/skip_comments", false);
	skip_tags_ = check("S&kip Override Tags", "findSkipTags", "tool/search_replace/skip_tags", false);
	left->addLayout(options);
	across->addLayout(left);

	auto *buttons = new QVBoxLayout;
	auto *find_next = new QPushButton(T("&Find next"));
	find_next->setObjectName("findNextButton");
	find_next->setDefault(true);
	auto *replace_next = new QPushButton(T("Replace &next"));
	replace_next->setObjectName("replaceNextButton");
	auto *replace_all = new QPushButton(T("Replace &all"));
	replace_all->setObjectName("replaceAllButton");
	auto *close = new QPushButton(T("Close"));
	close->setObjectName("findCloseButton");
	buttons->addWidget(find_next);
	buttons->addWidget(replace_next);
	buttons->addWidget(replace_all);
	buttons->addWidget(close);
	buttons->addStretch(1);
	replace_next->setVisible(with_replace);
	replace_all->setVisible(with_replace);
	across->addLayout(buttons);

	auto *limits = new QHBoxLayout;
	auto *field_box = new QGroupBox(T("In Field"));
	auto *field_rows = new QVBoxLayout(field_box);
	field_ = new QComboBox;
	field_->setObjectName("findField");
	for (const char *name : {"Text", "Style", "Actor", "Effect"}) field_->addItem(T(name));
	field_->setCurrentIndex(settings.value("tool/search_replace/field", 0).toInt());
	field_rows->addWidget(field_);
	limits->addWidget(field_box);

	auto *limit_box = new QGroupBox(T("Limit to"));
	auto *limit_rows = new QVBoxLayout(limit_box);
	limit_ = new QComboBox;
	limit_->setObjectName("findLimit");
	for (const char *name : {"All rows", "Selected rows"}) limit_->addItem(T(name));
	limit_->setCurrentIndex(settings.value("tool/search_replace/affect", 0).toInt());
	limit_rows->addWidget(limit_);
	limits->addWidget(limit_box);

	auto *rows = new QVBoxLayout(this);
	rows->addLayout(across);
	rows->addLayout(limits);

	connect(find_next, &QPushButton::clicked, this, &SearchDialog::FindNext);
	connect(replace_next, &QPushButton::clicked, this, &SearchDialog::ReplaceNext);
	connect(replace_all, &QPushButton::clicked, this, &SearchDialog::ReplaceAll);
	connect(close, &QPushButton::clicked, this, &QDialog::reject);
	connect(find_->lineEdit(), &QLineEdit::returnPressed, this, &SearchDialog::FindNext);
	if (replace_)
		connect(replace_->lineEdit(), &QLineEdit::returnPressed, this, &SearchDialog::ReplaceNext);

	find_->setFocus();
	find_->lineEdit()->selectAll();
}

subbl::SearchReplaceSettings SearchDialog::Collect() const {
	subbl::SearchReplaceSettings settings;
	settings.find = find_->currentText().toStdString();
	settings.replace_with = replace_ ? replace_->currentText().toStdString() : std::string();
	settings.field = subbl::SearchReplaceSettings::Field(field_->currentIndex());
	settings.limit_to = subbl::SearchReplaceSettings::Limit(limit_->currentIndex());
	settings.match_case = match_case_->isChecked();
	settings.use_regex = use_regex_->isChecked();
	settings.ignore_comments = skip_comments_->isChecked();
	settings.skip_tags = skip_tags_->isChecked();
	settings.exact_match = false;
	return settings;
}

void SearchDialog::Save() const {
	QSettings settings;
	settings.setValue("tool/search_replace/match_case", match_case_->isChecked());
	settings.setValue("tool/search_replace/regexp", use_regex_->isChecked());
	settings.setValue("tool/search_replace/skip_comments", skip_comments_->isChecked());
	settings.setValue("tool/search_replace/skip_tags", skip_tags_->isChecked());
	settings.setValue("tool/search_replace/field", field_->currentIndex());
	settings.setValue("tool/search_replace/affect", limit_->currentIndex());
	Remember("find", find_->currentText());
	if (replace_) Remember("replace", replace_->currentText());
}

void SearchDialog::Run(bool replace) {
	if (find_->currentText().isEmpty()) return;
	engine_.Configure(Collect());
	Save();

	subbl::SearchReplaceEngine::Caret at = caret ? caret() : subbl::SearchReplaceEngine::Caret{};
	bool found = false;
	try {
		found = replace ? engine_.ReplaceNext(doc_, at) : engine_.FindNext(doc_, at);
	} catch (std::exception const &e) {
		if (report) report(QString::fromUtf8(e.what()));
		return;
	}
	if (found && set_caret) set_caret(at);
	if (!found && report) report(T("No matches found."));
}

void SearchDialog::FindNext() { Run(false); }

void SearchDialog::ReplaceNext() { Run(true); }

void SearchDialog::ReplaceAll() {
	if (find_->currentText().isEmpty()) return;
	engine_.Configure(Collect());
	Save();
	int count = 0;
	try {
		count = engine_.ReplaceAll(doc_);
	} catch (std::exception const &e) {
		if (report) report(QString::fromUtf8(e.what()));
		return;
	}
	if (!report) return;
	report(count == 0 ? T("No matches found.")
	       : count == 1
	           ? T("One match was replaced.")
	           : T("%1 matches were replaced.").arg(count));
}

}
