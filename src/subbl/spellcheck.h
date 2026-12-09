// Spell checking with Hunspell (Aegisub spellchecker_hunspell.cpp and dialog_spellchecker.cpp).
#pragma once
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include <libaegisub/fs.h>

class Hunspell;

namespace agi::charset { class IconvWrapper; }

namespace subbl {

/// One language's dictionary. The words the person adds go into their own file, as in Aegisub.
class SpellChecker {
public:
	/// The languages that have both a .dic and a .aff in these folders, sorted, without repeats.
	static std::vector<std::string> Languages(std::vector<agi::fs::path> const& folders);
	/// Open `language` from the first folder that has it; null when no folder does.
	static std::unique_ptr<SpellChecker> Open(std::string const& language,
	                                          std::vector<agi::fs::path> const& folders,
	                                          agi::fs::path const& user_dictionary_folder);
	~SpellChecker();

	bool CheckWord(std::string const& word) const;
	std::vector<std::string> Suggestions(std::string const& word) const;
	/// False when the word cannot be written in the dictionary's own encoding.
	bool CanAddWord(std::string const& word) const;
	bool CanRemoveWord(std::string const& word) const;
	void AddWord(std::string const& word);
	void RemoveWord(std::string const& word);
	std::string const& Language() const { return language_; }
	/// The words the person has added to this language's dictionary, sorted.
	std::vector<std::string> CustomWords() const;
	/// Take all of them out at once.
	void ClearCustomWords();

private:
	SpellChecker() = default;
	void ReadUserDictionary();
	void WriteUserDictionary() const;

	std::unique_ptr<Hunspell> hunspell_;
	std::unique_ptr<agi::charset::IconvWrapper> conv_, rconv_;
	std::set<std::string> custom_words_;
	agi::fs::path user_dictionary_;
	std::string language_;
};

/// A word of the line's text: where it starts and how long it is (Aegisub's dialogue tokenizer, so
/// override tags and drawings are left out).
struct TextWord {
	size_t start = 0;
	size_t length = 0;
};
std::vector<TextWord> WordsOfLine(std::string const& text);

}
