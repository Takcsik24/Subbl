// Find, and Find and Replace, ported from Aegisub's `dialog_search_replace.cpp`: the same fields,
// the same options and the same three buttons, with the Replace half left out of the Find one.
#pragma once

#include "subbl/search_replace.h"

#include <QDialog>
#include <functional>

class QCheckBox;
class QComboBox;

namespace subbl { class Document; }

namespace subbl_qt {

class SearchDialog : public QDialog {
public:
	/// `with_replace` is Aegisub's `has_replace`: the Replace field and its two buttons.
	SearchDialog(subbl::Document &doc, subbl::SearchReplaceEngine &engine, bool with_replace,
	             QWidget *parent = nullptr);

	/// Where the caret in the edit box is, and where to put it: the shell wires these up, and a
	/// search without an edit box simply starts at the beginning of the line.
	std::function<subbl::SearchReplaceEngine::Caret()> caret;
	std::function<void(subbl::SearchReplaceEngine::Caret)> set_caret;
	/// What to say when a search finds nothing or a replace is done.
	std::function<void(QString const &)> report;

	/// The buttons, so the tests can press them.
	void FindNext();
	void ReplaceNext();
	void ReplaceAll();

private:
	subbl::SearchReplaceSettings Collect() const;
	void Save() const;
	void Run(bool replace);

	subbl::Document &doc_;
	subbl::SearchReplaceEngine &engine_;
	bool with_replace_ = false;
	QComboBox *find_ = nullptr;
	QComboBox *replace_ = nullptr;
	QCheckBox *match_case_ = nullptr;
	QCheckBox *use_regex_ = nullptr;
	QCheckBox *skip_comments_ = nullptr;
	QCheckBox *skip_tags_ = nullptr;
	QComboBox *field_ = nullptr;
	QComboBox *limit_ = nullptr;
};

}
