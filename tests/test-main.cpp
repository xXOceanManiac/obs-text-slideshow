#include "files.h"
#include "slideshow-state.h"
#include "utils.h"

#include <obs-module.h>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace {

int failures = 0;

void check(bool condition, const char *message)
{
	if (!condition) {
		std::cerr << "FAIL: " << message << '\n';
		++failures;
	}
}

void freeTexts(std::vector<char *> &texts)
{
	for (char *text : texts)
		bfree(text);
	texts.clear();
}

bool textsEqual(const std::vector<char *> &actual,
		const std::vector<std::string> &expected)
{
	if (actual.size() != expected.size())
		return false;
	for (size_t i = 0; i < actual.size(); ++i) {
		if (!actual[i] || std::string(actual[i]) != expected[i])
			return false;
	}
	return true;
}

std::filesystem::path writeFixture(const char *name, const std::string &data)
{
	const std::filesystem::path directory(TEST_SCRATCH_DIR);
	std::filesystem::create_directories(directory);
	const std::filesystem::path path = directory / name;
	std::ofstream file(path, std::ios::binary | std::ios::trunc);
	file.write(data.data(), static_cast<std::streamsize>(data.size()));
	file.close();
	return path;
}

void testTokenizer()
{
	std::string input = "alpha\r\n*\r\nbeta\n*\r\ngamma";
	std::vector<char> buffer(input.begin(), input.end());
	buffer.push_back('\0');
	std::vector<char *> tokens;
	const unsigned char flags =
		multichar_delim_strtok(buffer.data(), "*", tokens);
	check(flags == 0, "ordinary custom delimiters set no boundary flags");
	check(tokens.size() == 3, "custom delimiter creates three tokens");
	check(tokens.size() > 0 && std::string(tokens[0]) == "alpha",
	      "custom delimiter preserves the first CRLF token");
	check(tokens.size() > 1 && std::string(tokens[1]) == "beta",
	      "custom delimiter handles a CRLF separator");
	check(tokens.size() > 2 && std::string(tokens[2]) == "gamma",
	      "custom delimiter preserves the final token");
	check((multichar_delim_strtok(buffer.data(), nullptr, tokens) &
	       STRTOK_ERROR) != 0,
	      "null delimiter is rejected");

	input = "\n*\nonly\n*\n";
	buffer.assign(input.begin(), input.end());
	buffer.push_back('\0');
	tokens.clear();
	const unsigned char boundary_flags =
		multichar_delim_strtok(buffer.data(), "*", tokens);
	check((boundary_flags & START_WITH_DELIM) != 0,
	      "delimiter at buffer start is reported");
	check((boundary_flags & END_WITH_DELIM) != 0,
	      "delimiter at buffer end is reported");
	check(tokens.size() == 1 && std::string(tokens[0]) == "only",
	      "boundary delimiters do not create empty tokens");

	input = "alpha\n*not-a-separator\nomega";
	buffer.assign(input.begin(), input.end());
	buffer.push_back('\0');
	tokens.clear();
	multichar_delim_strtok(buffer.data(), "*", tokens);
	check(tokens.size() == 1 && std::string(tokens[0]) == input,
	      "delimiter text not on its own line remains content");

	input = "alpha\n\nbeta";
	buffer.assign(input.begin(), input.end());
	buffer.push_back('\0');
	tokens.clear();
	multichar_delim_strtok(buffer.data(), "", tokens);
	check(tokens.size() == 2 && std::string(tokens[0]) == "alpha" &&
		std::string(tokens[1]) == "beta",
	      "empty custom delimiter safely uses blank separator lines");
}

void testDefaultFileParsing()
{
	const auto path = writeFixture(
		"default.txt",
		"first line\ncontinued\n\nsecond\r\n\r\nthird");
	std::vector<char *> texts;
	load_text_from_file(texts, path.string().c_str());
	check(textsEqual(texts, {"first line\ncontinued", "second", "third"}),
	      "blank lines split default file input into multiline slides");
	freeTexts(texts);
	std::filesystem::remove(path);
}

void testCustomFileParsing()
{
	const auto path = writeFixture(
		"custom.txt", "alpha\r\n*\r\nbeta\n*\r\ngamma");
	std::vector<char *> texts;
	load_text_from_file(texts, path.string().c_str(), "*");
	check(textsEqual(texts, {"alpha", "beta", "gamma"}),
	      "custom delimiter file input creates expected slides");
	freeTexts(texts);
	std::filesystem::remove(path);

	const std::string first(254, 'a');
	const auto boundary_path =
		writeFixture("boundary.txt", first + "\n*\nsecond");
	load_text_from_file(texts, boundary_path.string().c_str(), "*");
	check(textsEqual(texts, {first, "second"}),
	      "custom delimiter split across 255-byte chunks is recovered");
	freeTexts(texts);
	std::filesystem::remove(boundary_path);

	const auto empty_delimiter_path =
		writeFixture("empty-delimiter.txt", "first\n\nsecond");
	load_text_from_file(texts, empty_delimiter_path.string().c_str(), "");
	check(textsEqual(texts, {"first", "second"}),
	      "empty custom delimiter file input is handled without a crash");
	freeTexts(texts);
	std::filesystem::remove(empty_delimiter_path);
}

void testEmptyAndUtf16Files()
{
	std::vector<char *> texts;
	const auto empty_path = writeFixture("empty.txt", "");
	load_text_from_file(texts, empty_path.string().c_str());
	check(texts.empty(), "empty file creates no slides");
	std::filesystem::remove(empty_path);

	const std::string utf16("\xFF\xFE" "A\0", 4);
	const auto utf16_path = writeFixture("utf16.txt", utf16);
	load_text_from_file(texts, utf16_path.string().c_str());
	check(texts.empty(), "UTF-16 BOM input is rejected");
	std::filesystem::remove(utf16_path);
}

void testStringHelpers()
{
	std::vector<char *> texts;
	check(append_new_text("alpha", texts), "append_new_text succeeds");
	char *combined = append_string(texts[0], " beta");
	check(combined != nullptr, "append_string succeeds");
	if (combined) {
		texts[0] = combined;
		check(std::string(texts[0]) == "alpha beta",
		      "append_string preserves both inputs");
	}
	freeTexts(texts);

	char lf[] = "line\n";
	remove_ending_new_line(lf);
	check(std::string(lf) == "line", "LF ending is removed");
	char crlf[] = "line\r\n";
	remove_ending_new_line(crlf);
	check(std::string(crlf) == "line", "CRLF ending is removed");
}

void testSlideshowState()
{
	check(slideshow_next_index(0, 3) == 1, "next advances index");
	check(slideshow_next_index(2, 3) == 0, "next wraps index");
	check(slideshow_next_index(0, 0) == 0, "next handles empty list");
	check(slideshow_previous_index(2, 3) == 1,
	      "previous decrements index");
	check(slideshow_previous_index(0, 3) == 2,
	      "previous wraps index");
	check(slideshow_previous_index(0, 0) == 0,
	      "previous handles empty list");
	check(slideshow_should_advance(false, false, false, false),
	      "automatic active slideshow advances");
	check(!slideshow_should_advance(true, false, false, false),
	      "deactivated pause behavior blocks advancement");
	check(!slideshow_should_advance(false, true, false, false),
	      "manual mode blocks timed advancement");
	check(!slideshow_should_advance(false, false, true, false),
	      "stopped state blocks advancement");
	check(!slideshow_should_advance(false, false, false, true),
	      "paused state blocks advancement");
}

} // namespace

int main()
{
	testTokenizer();
	testDefaultFileParsing();
	testCustomFileParsing();
	testEmptyAndUtf16Files();
	testStringHelpers();
	testSlideshowState();

	if (failures != 0) {
		std::cerr << failures << " test assertion(s) failed\n";
		return 1;
	}

	std::cout << "All parser and slideshow state assertions passed\n";
	return 0;
}
