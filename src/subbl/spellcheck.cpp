#include "spellcheck.h"

#include <libaegisub/ass/dialogue_parser.h>
#include <libaegisub/charset_conv.h>
#include <libaegisub/format.h>
#include <libaegisub/fs.h>
#include <libaegisub/io.h>
#include <libaegisub/line_iterator.h>

#include <algorithm>
#include <fstream>

#undef near
#include <hunspell.hxx>

namespace subbl {

namespace {

std::vector<std::string> Names(agi::fs::path const& folder, const char *filter) {
	std::vector<std::string> names;
	try {
		agi::fs::DirectoryIterator(folder, filter).GetAll(names);
	}
	catch (agi::fs::FileSystemError const&) {
		// a folder that is not there has no dictionaries
	}
	for (auto &name : names) name.resize(name.size() - 4);   // drop the extension
	std::sort(names.begin(), names.end());
	return names;
}

}

std::vector<std::string> SpellChecker::Languages(std::vector<agi::fs::path> const& folders) {
	// Aegisub: a language counts only when both files are there
	std::vector<std::string> dic, aff;
	for (auto const& folder : folders) {
		for (auto const& name : Names(folder, "*.dic")) dic.push_back(name);
		for (auto const& name : Names(folder, "*.aff")) aff.push_back(name);
	}
	std::sort(dic.begin(), dic.end());
	std::sort(aff.begin(), aff.end());
	std::vector<std::string> both;
	std::set_intersection(dic.begin(), dic.end(), aff.begin(), aff.end(), std::back_inserter(both));
	both.erase(std::unique(both.begin(), both.end()), both.end());
	return both;
}

std::unique_ptr<SpellChecker> SpellChecker::Open(std::string const& language,
                                                 std::vector<agi::fs::path> const& folders,
                                                 agi::fs::path const& user_dictionary_folder) {
	if (language.empty()) return nullptr;
	for (auto const& folder : folders) {
		const agi::fs::path aff = folder / agi::format("%s.aff", language);
		const agi::fs::path dic = folder / agi::format("%s.dic", language);
		if (!agi::fs::FileExists(aff) || !agi::fs::FileExists(dic)) continue;

		std::unique_ptr<SpellChecker> checker(new SpellChecker);
		checker->language_ = language;
#ifdef _WIN32
		// the prefix makes hunspell take the paths as UTF-8 and use _wfopen, as in Aegisub
		checker->hunspell_ = std::make_unique<Hunspell>(("\\\\?\\" + aff.string()).c_str(),
		                                                ("\\\\?\\" + dic.string()).c_str());
#else
		checker->hunspell_ = std::make_unique<Hunspell>(aff.string().c_str(), dic.string().c_str());
#endif
		if (!checker->hunspell_) return nullptr;
		checker->conv_ = std::make_unique<agi::charset::IconvWrapper>("utf-8",
		                                                              checker->hunspell_->get_dic_encoding());
		checker->rconv_ = std::make_unique<agi::charset::IconvWrapper>(checker->hunspell_->get_dic_encoding(),
		                                                               "utf-8");
		checker->user_dictionary_ = user_dictionary_folder / agi::format("user_%s.dic", language);
		checker->ReadUserDictionary();
		for (auto const& word : checker->custom_words_) {
			try { checker->hunspell_->add(checker->conv_->Convert(word)); }
			catch (agi::charset::ConvError const&) { }
		}
		return checker;
	}
	return nullptr;
}

SpellChecker::~SpellChecker() = default;

bool SpellChecker::CheckWord(std::string const& word) const {
	if (!hunspell_) return true;
	try { return hunspell_->spell(conv_->Convert(word)); }
	catch (agi::charset::ConvError const&) { return false; }
}

std::vector<std::string> SpellChecker::Suggestions(std::string const& word) const {
	std::vector<std::string> suggestions;
	if (!hunspell_) return suggestions;
	std::string converted;
	try { converted = conv_->Convert(word); }
	catch (agi::charset::ConvError const&) { return suggestions; }
	for (auto const& result : hunspell_->suggest(converted)) {
		try { suggestions.push_back(rconv_->Convert(result)); }
		catch (agi::charset::ConvError const&) { }
	}
	return suggestions;
}

bool SpellChecker::CanAddWord(std::string const& word) const {
	if (!hunspell_) return false;
	try {
		conv_->Convert(word);
		return true;
	}
	catch (agi::charset::ConvError const&) { return false; }
}

bool SpellChecker::CanRemoveWord(std::string const& word) const { return custom_words_.count(word) != 0; }

void SpellChecker::AddWord(std::string const& word) {
	if (!hunspell_ || !CanAddWord(word)) return;
	hunspell_->add(conv_->Convert(word));
	if (custom_words_.insert(word).second) WriteUserDictionary();
}

void SpellChecker::RemoveWord(std::string const& word) {
	if (!hunspell_) return;
	try { hunspell_->remove(conv_->Convert(word)); }
	catch (agi::charset::ConvError const&) { }
	auto found = custom_words_.find(word);
	if (found != custom_words_.end()) {
		custom_words_.erase(found);
		WriteUserDictionary();
	}
}

std::vector<std::string> SpellChecker::CustomWords() const {
	return std::vector<std::string>(custom_words_.begin(), custom_words_.end());
}

void SpellChecker::ClearCustomWords() {
	if (custom_words_.empty()) return;
	for (auto const& word : custom_words_) {
		try { hunspell_->remove(conv_->Convert(word)); }
		catch (agi::charset::ConvError const&) { }
	}
	custom_words_.clear();
	WriteUserDictionary();
}

void SpellChecker::ReadUserDictionary() {
	custom_words_.clear();
	try {
		auto stream = agi::io::Open(user_dictionary_);
		// the first line holds the count, as in Aegisub
		std::copy_if(++agi::line_iterator<std::string>(*stream), agi::line_iterator<std::string>(),
		             std::inserter(custom_words_, custom_words_.end()),
		             [](auto const& line) { return !line.empty(); });
	}
	catch (agi::fs::FileNotFound const&) {
		// there is no user dictionary yet
	}
}

void SpellChecker::WriteUserDictionary() const {
	agi::fs::CreateDirectory(user_dictionary_.parent_path());
	agi::io::Save writer(user_dictionary_);
	writer.Get() << custom_words_.size() << "\n";
	for (auto const& word : custom_words_) writer.Get() << word << "\n";
}

std::vector<TextWord> WordsOfLine(std::string const& text) {
	auto tokens = agi::ass::TokenizeDialogueBody(text);
	agi::ass::SplitWords(text, tokens);
	std::vector<TextWord> words;
	size_t start = 0;
	for (auto const& token : tokens) {
		if (token.type == agi::ass::DialogueTokenType::WORD) words.push_back({start, token.length});
		start += token.length;
	}
	return words;
}

}
