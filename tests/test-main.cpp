#include "files.h"
#include "overlay-cue.h"
#include "overlay-preset.h"
#include "slideshow-state.h"
#include "utils.h"

#include <obs-module.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <cmath>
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

bool nearlyEqual(float actual, float expected, float epsilon = 0.01f)
{
	return std::fabs(actual - expected) <= epsilon;
}

bool rectInsideRect(const OverlayRect &inner, const OverlayRect &outer)
{
	const float epsilon = 0.01f;
	return inner.x >= outer.x - epsilon && inner.y >= outer.y - epsilon &&
	       inner.x + inner.width <= outer.x + outer.width + epsilon &&
	       inner.y + inner.height <= outer.y + outer.height + epsilon;
}

size_t countTextRole(const std::vector<OverlayTextItem> &items,
		     OverlayTextRole role)
{
	return static_cast<size_t>(std::count_if(
		items.begin(), items.end(),
		[role](const OverlayTextItem &item) { return item.role == role; }));
}

float firstFontForRole(const std::vector<OverlayTextItem> &items,
		       OverlayTextRole role)
{
	for (const OverlayTextItem &item : items) {
		if (item.role == role)
			return item.font_size;
	}
	return -1.0f;
}

const OverlayTextItem *firstItemForRole(
	const std::vector<OverlayTextItem> &items, OverlayTextRole role)
{
	for (const OverlayTextItem &item : items) {
		if (item.role == role)
			return &item;
	}
	return nullptr;
}

size_t visualLineCount(const std::string &text)
{
	if (text.empty())
		return 0;
	return 1 + static_cast<size_t>(std::count(text.begin(), text.end(), '\n'));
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

void testOverlayPresetCompatibility()
{
	obs_data_t *settings = obs_data_create();
	check(overlay_preset_from_settings(settings) == OverlayPreset::Legacy,
	      "a saved source without a preset loads as legacy");
	overlay_set_default_preset(settings);
	check(std::string(obs_data_get_default_string(settings,
						      S_OVERLAY_PRESET)) ==
		      OVERLAY_PRESET_LEGACY,
	      "the serialized preset default is legacy");

	const OverlayPreset presets[] = {
		OverlayPreset::Legacy,
		OverlayPreset::HymnLyrics,
		OverlayPreset::Speaker,
		OverlayPreset::Quote,
	};
	for (OverlayPreset preset : presets) {
		obs_data_set_string(settings, S_OVERLAY_PRESET,
				    overlay_preset_name(preset));
		check(overlay_preset_from_settings(settings) == preset,
		      "preset setting round-trips through OBS data");
	}
	obs_data_set_string(settings, S_OVERLAY_PRESET, "future-value");
	check(overlay_preset_from_settings(settings) == OverlayPreset::Legacy,
	      "an unknown preset safely falls back to legacy");
	obs_data_release(settings);
}

void testOverlayContentInterpretation()
{
	OverlayContent content = overlay_interpret_content(
		OverlayPreset::HymnLyrics, "Line one\n\nLine three");
	check(content.primary == "Line one\n\nLine three" &&
		      content.secondary.empty(),
	      "hymn lyrics preserve the complete slide and line breaks");

	content = overlay_interpret_content(
		OverlayPreset::Speaker,
		"\n  Alice Example  \r\n\t\n Relief Society President \n Sunday Message ");
	check(content.primary == "Alice Example",
	      "speaker uses the first non-empty line as the name");
	check(content.secondary ==
		      "Relief Society President\nSunday Message",
	      "speaker joins remaining non-empty lines as details");
	content = overlay_interpret_content(OverlayPreset::Speaker,
					    "\nAlice Example\n");
	check(content.primary == "Alice Example" && content.secondary.empty(),
	      "a name-only speaker slide remains valid");

	content = overlay_interpret_content(
		OverlayPreset::Quote,
		"Be still\nand know.\n\xE2\x80\x94 Psalm 46:10\n");
	check(content.primary == "Be still\nand know.",
	      "quote removes only a recognized final attribution line");
	check(content.secondary == "\xE2\x80\x94 Psalm 46:10",
	      "quote preserves an em-dash attribution for display");
	content = overlay_interpret_content(OverlayPreset::Quote,
					    "Words\n\xE2\x80\x93 Author");
	check(content.secondary == "\xE2\x80\x93 Author",
	      "quote recognizes an en-dash attribution");
	content = overlay_interpret_content(OverlayPreset::Quote,
					    "Words\n-- Author");
	check(content.secondary == "-- Author",
	      "quote recognizes a double-hyphen attribution");
	content = overlay_interpret_content(OverlayPreset::Quote,
					    "Words\n- not attribution");
	check(content.primary == "Words\n- not attribution" &&
		      content.secondary.empty(),
	      "quote keeps an unrecognized final line in the quotation");
}

void testOverlayLayouts()
{
	const OverlayCanvas canvases[] = {
		{1280, 720},
		{1920, 1080},
		{2560, 1440},
		{1024, 768},
	};
	const OverlayPreset presets[] = {
		OverlayPreset::HymnLyrics,
		OverlayPreset::Speaker,
		OverlayPreset::Quote,
	};

	for (OverlayCanvas canvas : canvases) {
		for (OverlayPreset preset : presets) {
			const OverlayLayout layout =
				overlay_calculate_layout(preset, canvas);
			check(layout.canvas.width == canvas.width &&
				      layout.canvas.height == canvas.height,
			      "layout retains the requested canvas size");
			check(overlay_rect_inside_canvas(layout.banner, canvas),
			      "banner remains inside the canvas");
			check(overlay_rect_inside_canvas(layout.text_safe, canvas),
			      "text-safe region remains inside the canvas");
			check(overlay_rect_inside_canvas(layout.primary_text,
							canvas),
			      "primary text region remains inside the canvas");
			check(nearlyEqual(layout.banner.y + layout.banner.height,
					  static_cast<float>(canvas.height)),
			      "modern banner reaches the bottom canvas edge");

			if (preset == OverlayPreset::HymnLyrics) {
				const float share = layout.banner.height /
						    static_cast<float>(canvas.height);
				check(nearlyEqual(
					      share,
					      overlay_style::HYMN_BANNER_HEIGHT),
				      "hymn banner retains its exact 26 percent height");
				check(share >= 0.25f && share <= 0.30f,
				      "hymn banner uses the lower 25-30 percent");
				check(nearlyEqual(
					      layout.side_fade_width,
					      canvas.width *
						      overlay_style::HYMN_SIDE_FADE_WIDTH),
				      "hymn fade uses the shared normalized width");
				const float left = layout.banner.x;
				const float right = left + layout.banner.width;
				check(nearlyEqual(
					      overlay_hymn_opacity_at(layout, left),
					      0.0f),
				      "hymn banner is fully transparent at its left edge");
				check(nearlyEqual(
					      overlay_hymn_opacity_at(layout, right),
					      0.0f),
				      "hymn banner is fully transparent at its right edge");
				check(nearlyEqual(
					      overlay_hymn_opacity_at(
						      layout,
						      left + layout.banner.width * 0.5f),
					      overlay_style::HYMN_BANNER_OPACITY),
				      "hymn banner retains stable central opacity");
			} else {
				check(nearlyEqual(layout.fade_inner_top_x,
						  canvas.width * 0.45f),
				      "top stable region ends at 45 percent");
				check(nearlyEqual(layout.fade_outer_top_x,
						  canvas.width * 0.53f),
				      "top fade ends at 53 percent");
				check(nearlyEqual(layout.fade_inner_bottom_x,
						  canvas.width * 0.57f),
				      "bottom stable region ends at 57 percent");
				check(nearlyEqual(layout.fade_outer_bottom_x,
						  canvas.width * 0.65f),
				      "bottom fade ends at 65 percent");
				check(layout.text_safe.x + layout.text_safe.width <=
					      layout.fade_inner_top_x,
				      "text-safe region ends before the transition");
				check(nearlyEqual(
					      layout.text_safe.x,
					      canvas.width *
						      overlay_style::LOWER_THIRD_TEXT_LEFT),
				      "lower-third text uses the normalized left inset");
			}

			const OverlayContent content =
				overlay_interpret_content(
					preset,
					preset == OverlayPreset::Speaker
						? "Alex Example\nMeeting Speaker"
						: "A representative line of overlay text\nSecond line\n-- Attribution");
			const auto items =
				overlay_build_text_items(preset, content, layout);
			for (const OverlayTextItem &item : items) {
				check(overlay_rect_inside_canvas(item.bounds,
								canvas),
				      "every text item remains inside the canvas");
				if (preset != OverlayPreset::HymnLyrics) {
					check(item.bounds.x + item.bounds.width <=
						      layout.fade_inner_top_x,
					      "text item does not enter the transition");
				}
				check(rectInsideRect(item.bounds, layout.text_safe),
				      "text item remains inside its assigned safe region");
			}
		}
	}
}

void testOverlayTypographyScales()
{
	const OverlayCanvas canvases[] = {
		{1280, 720},
		{1920, 1080},
		{2560, 1440},
		{1024, 768},
	};
	for (OverlayCanvas canvas : canvases) {
		const float height = static_cast<float>(canvas.height);
		OverlayLayout layout = overlay_calculate_layout(
			OverlayPreset::HymnLyrics, canvas);
		auto items = overlay_build_text_items(
			OverlayPreset::HymnLyrics,
			{"First lyric line\nSecond lyric line", {}}, layout);
		check(countTextRole(items, OverlayTextRole::Lyrics) == 2,
		      "normal hymn lyrics retain two intentional lines");
		check(nearlyEqual(firstFontForRole(items, OverlayTextRole::Lyrics),
				  height * overlay_style::HYMN_FONT_SCALE),
		      "two-line hymn typography follows the canvas scale");

		layout = overlay_calculate_layout(OverlayPreset::Speaker, canvas);
		items = overlay_build_text_items(
			OverlayPreset::Speaker,
			{"Alex Example", "Meeting Speaker"}, layout);
		check(nearlyEqual(firstFontForRole(items, OverlayTextRole::Primary),
				  height *
					  overlay_style::SPEAKER_NAME_FONT_SCALE),
		      "speaker-name typography follows the canvas scale");
		check(nearlyEqual(firstFontForRole(items, OverlayTextRole::Secondary),
				  height * overlay_style::
					  SPEAKER_DETAIL_FONT_SCALE),
		      "speaker-detail typography follows the canvas scale");

		layout = overlay_calculate_layout(OverlayPreset::Quote, canvas);
		items = overlay_build_text_items(
			OverlayPreset::Quote,
			{"Faith carries us.", "\xE2\x80\x94 Author"}, layout);
		check(nearlyEqual(firstFontForRole(items, OverlayTextRole::Primary),
				  height * overlay_style::QUOTE_TEXT_FONT_SCALE),
		      "quote typography follows the canvas scale");
		check(nearlyEqual(firstFontForRole(items, OverlayTextRole::Secondary),
				  height * overlay_style::
					  QUOTE_ATTRIBUTION_FONT_SCALE),
			      "quote-attribution typography follows the canvas scale");
	}

	const auto modern = overlay_build_text_items(
		OverlayPreset::Speaker,
		{"Alex Example", "Meeting Speaker"},
		overlay_calculate_layout(OverlayPreset::Speaker, {1920, 1080}));
	const OverlayTextItem *name =
		firstItemForRole(modern, OverlayTextRole::Primary);
	const OverlayTextItem *detail =
		firstItemForRole(modern, OverlayTextRole::Secondary);
	check(name && name->weight == OverlayFontWeight::Semibold,
	      "speaker names request the semibold-or-bold weight");
	check(detail && detail->weight == OverlayFontWeight::Regular,
	      "speaker details request regular weight");
	check(firstFontForRole(modern, OverlayTextRole::Primary) >= 72.0f &&
		      firstFontForRole(modern, OverlayTextRole::Primary) <= 78.0f,
	      "1080p speaker names remain in the 72-78px range");
	check(firstFontForRole(modern, OverlayTextRole::Secondary) >= 37.0f &&
		      firstFontForRole(modern, OverlayTextRole::Secondary) <= 44.0f,
	      "1080p speaker details remain in the 37-44px range");

	const auto hymn = overlay_build_text_items(
		OverlayPreset::HymnLyrics, {"First line\nSecond line", {}},
		overlay_calculate_layout(OverlayPreset::HymnLyrics,
					 {1920, 1080}));
	const OverlayTextItem *lyric =
		firstItemForRole(hymn, OverlayTextRole::Lyrics);
	check(lyric && lyric->font_size >= 58.0f && lyric->font_size <= 62.0f,
	      "normal 1080p hymn lyrics remain in the 58-62px range");
	check(lyric && lyric->weight == OverlayFontWeight::Medium,
	      "hymn lyrics request Medium with a Regular fallback");

	const auto quote = overlay_build_text_items(
		OverlayPreset::Quote, {"Faith carries us.", "\xE2\x80\x94 Author"},
		overlay_calculate_layout(OverlayPreset::Quote, {1920, 1080}));
	check(firstFontForRole(quote, OverlayTextRole::Primary) >= 44.0f &&
		      firstFontForRole(quote, OverlayTextRole::Primary) <= 46.0f,
	      "normal 1080p quotations remain in the 44-46px range");
	check(firstFontForRole(quote, OverlayTextRole::Secondary) >= 28.0f &&
		      firstFontForRole(quote, OverlayTextRole::Secondary) <= 31.0f,
	      "1080p attributions remain in the 28-31px range");
	check(overlay_style::QUOTE_TEXT_MIN_FONT_SCALE * 1080.0f >= 34.0f &&
		      overlay_style::QUOTE_TEXT_MIN_FONT_SCALE * 1080.0f <= 36.0f,
	      "long quotations retain the 34-36px minimum target");
	check(overlay_style::HYMN_LINE_SPACING >= 1.14f &&
		      overlay_style::HYMN_LINE_SPACING <= 1.15f &&
		      overlay_style::LOWER_THIRD_LINE_SPACING >= 1.15f &&
		      overlay_style::LOWER_THIRD_LINE_SPACING <= 1.20f,
	      "modern multiline blocks use restrained broadcast line spacing");
	check(std::string(overlay_style::LINUX_FONT_FACE) == "Noto Sans" &&
		      std::string(overlay_style::LINUX_FONT_FALLBACK) ==
			      "DejaVu Sans" &&
		      std::string(overlay_style::WINDOWS_FONT_FACE) ==
			      "Segoe UI" &&
		      std::string(overlay_style::WINDOWS_FONT_FALLBACK) == "Arial",
	      "modern presets document the native sans-serif fallback chain");

	check(overlay_style::BANNER_RED == 0 &&
		      overlay_style::BANNER_GREEN == 81 &&
		      overlay_style::BANNER_BLUE == 117,
	      "modern banners use the exact shared #005175 palette");
	check(overlay_style::HYMN_BANNER_OPACITY >= 0.84f &&
		      overlay_style::HYMN_BANNER_OPACITY <= 0.88f &&
		      overlay_style::LOWER_THIRD_BANNER_OPACITY >= 0.84f &&
		      overlay_style::LOWER_THIRD_BANNER_OPACITY <= 0.88f,
	      "stable modern banner opacity remains in the SDR target range");
}

void testLowerThirdFade()
{
	const OverlayLayout layout = overlay_calculate_layout(
		OverlayPreset::Speaker, {1920, 1080});
	for (float y : {0.0f, 0.25f, 0.5f, 0.75f, 1.0f}) {
		const float inner = overlay_lower_third_fade_inner_x(layout, y);
		const float outer = overlay_lower_third_fade_outer_x(layout, y);
		check(inner < outer, "beveled fade has a positive width");
		check(layout.text_safe.x + layout.text_safe.width <= inner,
		      "text-safe boundary remains before the beveled fade");
		check(nearlyEqual(overlay_lower_third_opacity_at(
					 layout, inner, y),
			      overlay_style::LOWER_THIRD_BANNER_OPACITY),
		      "beveled fade is continuous with stable banner opacity");
		check(nearlyEqual(
			      overlay_lower_third_opacity_at(layout, outer, y),
			      0.0f),
		      "beveled fade reaches full transparency at its outer edge");
		check(nearlyEqual(overlay_lower_third_opacity_at(
					 layout, outer + 100.0f, y),
			      0.0f),
		      "pixels beyond the beveled fade remain transparent");

		float previous = overlay_style::LOWER_THIRD_BANNER_OPACITY;
		for (size_t step = 1; step <= 100; ++step) {
			const float x = inner + (outer - inner) *
				static_cast<float>(step) / 100.0f;
			const float opacity =
				overlay_lower_third_opacity_at(layout, x, y);
			check(opacity <= previous + 0.0001f,
			      "beveled fade alpha decreases monotonically");
			check(previous - opacity < 0.02f,
			      "beveled fade alpha changes continuously");
			previous = opacity;
		}
	}
}

void testRuntimeQuoteWrapping()
{
	const std::string sample =
		"Faith is not to have a perfect knowledge of things;\n"
		"therefore if ye have faith ye hope for things which are not seen, which are true.\n"
		"\xE2\x80\x94 Alma 32:21";
	const OverlayContent content =
		overlay_interpret_content(OverlayPreset::Quote, sample);
	check(content.secondary == "\xE2\x80\x94 Alma 32:21",
	      "runtime quote sample retains its detected attribution");
	const OverlayLayout layout = overlay_calculate_layout(
		OverlayPreset::Quote, {1920, 1080});
	const auto items =
		overlay_build_text_items(OverlayPreset::Quote, content, layout);
	check(countTextRole(items, OverlayTextRole::Primary) == 1,
	      "runtime quote uses one cohesive quotation child");
	check(countTextRole(items, OverlayTextRole::Secondary) == 1,
	      "runtime quote keeps attribution on one line");
	check(nearlyEqual(firstFontForRole(items, OverlayTextRole::Primary),
			  44.0f),
	      "runtime quote renders at the 1080p 44px target");
	check(nearlyEqual(firstFontForRole(items, OverlayTextRole::Secondary),
			  30.0f),
	      "runtime attribution renders at the 1080p 30px target");
	check(nearlyEqual(layout.text_safe.width / 1920.0f, 0.367f),
	      "quote safe width ends at the 41.5 percent fade boundary");
	const std::string expected_quote =
		"Faith is not to have a perfect\n"
		"knowledge of things; therefore if\n"
		"ye have faith ye hope for things\n"
		"which are not seen, which are true.";
	const OverlayTextItem *quote =
		firstItemForRole(items, OverlayTextRole::Primary);
	check(quote && visualLineCount(quote->text) == 4,
	      "the Alma quotation contains four joined visual lines");
	check(quote && quote->text == expected_quote,
	      "the Alma quotation uses balanced shared-model line breaks");
	check(quote && quote->weight == OverlayFontWeight::Regular,
	      "quotation text requests regular weight");
	const OverlayTextItem *attribution =
		firstItemForRole(items, OverlayTextRole::Secondary);
	check(attribution &&
		      attribution->weight == OverlayFontWeight::Semibold,
	      "quote attribution requests the semibold-or-bold weight");
	check(quote && attribution &&
		      attribution->bounds.y >
			      quote->bounds.y + quote->bounds.height,
	      "quotation and attribution retain a clear visual gap");
	if (quote && attribution) {
		const float top_gap = quote->bounds.y - layout.text_safe.y;
		const float bottom_gap = layout.text_safe.y +
			layout.text_safe.height - attribution->bounds.y -
			attribution->bounds.height;
		check(nearlyEqual(top_gap, bottom_gap),
		      "quotation and attribution are centered as one group");
	}

	const auto unattributed = overlay_build_text_items(
		OverlayPreset::Quote, {"A quotation without attribution.", {}},
		layout);
	check(countTextRole(unattributed, OverlayTextRole::Primary) == 1 &&
		      countTextRole(unattributed, OverlayTextRole::Secondary) == 0,
	      "quote attribution remains an optional separate child");
}

void testSpeakerDetailFitting()
{
	const OverlayLayout layout = overlay_calculate_layout(
		OverlayPreset::Speaker, {1920, 1080});
	auto items = overlay_build_text_items(
		OverlayPreset::Speaker,
		{"Elder Example", "Of the Quorum of the Twelve Apostles"}, layout);
	check(countTextRole(items, OverlayTextRole::Secondary) == 1,
	      "the runtime speaker uses one cohesive detail child");
	const OverlayTextItem *detail =
		firstItemForRole(items, OverlayTextRole::Secondary);
	check(detail && visualLineCount(detail->text) == 1,
	      "the runtime speaker subtitle remains one visual line");
	const float fitted = firstFontForRole(items, OverlayTextRole::Secondary);
	check(fitted >= 37.0f && fitted <= 44.0f,
	      "a fitting speaker subtitle shrinks only within the 37-44px range");

	items = overlay_build_text_items(
		OverlayPreset::Speaker,
		{"Elder Example",
		 "A deliberately much longer calling or talk title that cannot fit safely on one visual line"},
		layout);
	check(countTextRole(items, OverlayTextRole::Secondary) == 1,
	      "a long speaker subtitle remains one cohesive detail child");
	detail = firstItemForRole(items, OverlayTextRole::Secondary);
	check(detail && visualLineCount(detail->text) > 1,
	      "a genuinely long speaker subtitle wraps in the shared model");
	check(detail && detail->font_size >= 37.0f,
	      "wrapped speaker details remain at a readable font size");

	items = overlay_build_text_items(
		OverlayPreset::Speaker,
		{"Elder Example", "First semantic detail\nSecond semantic detail"},
		layout);
	detail = firstItemForRole(items, OverlayTextRole::Secondary);
	check(detail && detail->text ==
				"First semantic detail\nSecond semantic detail",
	      "multiple speaker detail lines remain in one native child");
	const OverlayTextItem *name =
		firstItemForRole(items, OverlayTextRole::Primary);
	check(name && countTextRole(items, OverlayTextRole::Primary) == 1,
	      "speaker names use one native child");
	if (name && detail) {
		const float top_gap = name->bounds.y - layout.text_safe.y;
		const float bottom_gap = layout.text_safe.y +
			layout.text_safe.height - detail->bounds.y -
			detail->bounds.height;
		check(nearlyEqual(top_gap, bottom_gap),
		      "speaker name and details are centered as one group");
	}
}

void testOverlayFallbackAndEmptySlides()
{
	const OverlayCanvas fallback = overlay_resolve_canvas(0, 0);
	check(fallback.width == overlay_style::FALLBACK_CANVAS_WIDTH &&
		      fallback.height == overlay_style::FALLBACK_CANVAS_HEIGHT,
	      "missing video information uses the documented canvas fallback");
	const OverlayCanvas partial = overlay_resolve_canvas(1920, 0);
	check(partial.width == overlay_style::FALLBACK_CANVAS_WIDTH &&
		      partial.height == overlay_style::FALLBACK_CANVAS_HEIGHT,
	      "partial video information also uses a coherent fallback");

	const OverlayCanvas canvas = {1920, 1080};
	for (OverlayPreset preset : {OverlayPreset::HymnLyrics,
				     OverlayPreset::Speaker,
				     OverlayPreset::Quote}) {
		const OverlayContent empty =
			overlay_interpret_content(preset, "\n\n");
		const auto items = overlay_build_text_items(
			preset, empty, overlay_calculate_layout(preset, canvas));
		check(items.empty(), "empty modern slides create no text items");
	}

	const OverlayLayout legacy =
		overlay_calculate_layout(OverlayPreset::Legacy, canvas);
	check(nearlyEqual(legacy.banner.width, 0.0f) &&
		      nearlyEqual(legacy.banner.height, 0.0f),
	      "legacy layout remains outside the modern overlay geometry");
	check(overlay_build_text_items(OverlayPreset::Legacy, {"Legacy", {}},
				       legacy)
		      .empty(),
	      "legacy text remains outside modern text composition");
}

void testCueDirectiveParsing()
{
	const std::string speaker_raw =
		"\n \t\n  @PRESET SPEAKER  \nDavid A. Bednar\n"
		"Of the Quorum of the Twelve Apostles";
	const OverlayParsedCue speaker =
		overlay_parse_cue(speaker_raw, OverlayPreset::Legacy);
	check(speaker.raw_text == speaker_raw,
	      "cue parsing preserves the exact stored source text");
	check(speaker.directive_present &&
		      speaker.effective_preset == OverlayPreset::Speaker,
	      "the first non-empty directive ignores case and whitespace");
	check(speaker.renderable_content.find("@PRESET") == std::string::npos,
	      "the directive is removed from renderable content");
	check(speaker.speaker_name == "David A. Bednar" &&
		      speaker.speaker_detail ==
			      "Of the Quorum of the Twelve Apostles",
	      "speaker cues separate one name from cohesive details");
	check(speaker.dock_label == "Speaker — David A. Bednar",
	      "speaker cues expose a concise operator label");

	const OverlayParsedCue name_only = overlay_parse_cue(
		"@preset speaker\nRussell M. Nelson", OverlayPreset::Quote);
	check(name_only.speaker_name == "Russell M. Nelson" &&
		      name_only.speaker_detail.empty(),
	      "name-only speaker cues remain valid");

	const OverlayParsedCue later = overlay_parse_cue(
		"Visible first\n@preset clear", OverlayPreset::HymnLyrics);
	check(!later.directive_present &&
		      later.effective_preset == OverlayPreset::HymnLyrics &&
		      later.renderable_content == "Visible first\n@preset clear",
	      "directives after the first non-empty line remain ordinary content");

	const OverlayParsedCue untagged = overlay_parse_cue(
		"Existing saved slide", OverlayPreset::Quote);
	check(!untagged.directive_present &&
		      untagged.effective_preset == OverlayPreset::Quote &&
		      untagged.renderable_content == "Existing saved slide",
	      "untagged cues use the source-level preset unchanged");
}

void testCuePresetContent()
{
	for (const std::string &prefix : {std::string("—"), std::string("–"),
					 std::string("--")}) {
		const OverlayParsedCue cue = overlay_parse_cue(
			"@preset quote\nFaith and hope.\n" + prefix +
				" Alma 32:21",
			OverlayPreset::Legacy);
		check(cue.quote_text == "Faith and hope." &&
			      cue.quote_attribution == prefix + " Alma 32:21",
		      "all supported quote attribution prefixes are recognized");
	}

	const OverlayParsedCue no_attribution = overlay_parse_cue(
		"@preset quote\nFaith and hope.\nAlma explains the principle.",
		OverlayPreset::Legacy);
	check(no_attribution.quote_attribution.empty() &&
		      no_attribution.quote_text ==
			      "Faith and hope.\nAlma explains the principle.",
	      "a final line without a dash remains quotation text");

	const OverlayParsedCue one_line = overlay_parse_cue(
		"@preset hymn\nCome, follow me.", OverlayPreset::Speaker);
	check(one_line.hymn_visual_line_count == 1 &&
		      one_line.validation == OverlayCueValidation::Valid,
	      "a one-line hymn cue is valid");
	const OverlayParsedCue two_lines = overlay_parse_cue(
		"@preset hymn\nHis house shall there be reared,\n"
		"His glory to display,",
		OverlayPreset::Speaker);
	check(two_lines.hymn_visual_line_count == 2,
	      "the hymn directive is excluded from the two-line count");
	const OverlayParsedCue too_many = overlay_parse_cue(
		"@preset hymn\nOne\nTwo\nThree", OverlayPreset::Legacy);
	check(too_many.hymn_visual_line_count == 3 &&
		      too_many.validation == OverlayCueValidation::HymnTooManyLines &&
		      !too_many.warning.empty() &&
		      too_many.dock_label ==
			      "Hymn warning — split into two slides",
	      "more than two visible hymn lines produce log and dock warnings");

	const OverlayParsedCue clear = overlay_parse_cue(
		"@preset clear\ntext that must not air", OverlayPreset::Speaker);
	check(clear.clear && clear.renderable_content.empty() &&
		      clear.dock_label == "Clear" &&
		      !clear.warning.empty() &&
		      overlay_cue_requires_full_canvas(clear),
	      "Clear is a navigable full-canvas cue that suppresses and warns about content");
	const OverlayLayout clear_layout = overlay_calculate_layout(
		OverlayPreset::Clear, {1920, 1080});
	check(clear_layout.canvas.width == 1920 &&
		      clear_layout.canvas.height == 1080 &&
		      nearlyEqual(clear_layout.banner.width, 0.0f) &&
		      overlay_build_text_items(OverlayPreset::Clear, {"hidden", {}},
					       clear_layout)
			      .empty(),
	      "Clear retains full-canvas dimensions while rendering transparency");

	for (const std::string &raw : {std::string("@preset unknown\nExample"),
				       std::string("@preset   \nExample")}) {
		const OverlayParsedCue invalid =
			overlay_parse_cue(raw, OverlayPreset::HymnLyrics);
		check(invalid.effective_preset == OverlayPreset::Invalid &&
			      invalid.renderable_content.empty() &&
			      invalid.validation ==
				      OverlayCueValidation::InvalidDirective &&
			      !invalid.warning.empty() &&
			      invalid.dock_label.rfind("Invalid preset — ", 0) == 0,
		      "unknown and missing preset names fail transparent and live-safe");
	}
}

void testCueInputModesAndPersistence()
{
	const std::string manual = "@preset clear";
	const OverlayParsedCue manual_cue =
		overlay_parse_cue(manual, OverlayPreset::Legacy);
	check(manual_cue.clear && manual_cue.raw_text == manual,
	      "manual text input preserves and parses Clear cues");

	const auto single_path = writeFixture(
		"mixed-cues.txt",
		"@preset speaker\nName\nTitle\n\n@preset clear\n\n"
		"@preset hymn\nLine one\nLine two");
	std::vector<char *> entries;
	load_text_from_file(entries, single_path.string().c_str());
	check(entries.size() == 3,
	      "the existing blank-line delimiter preserves three mixed cues");
	if (entries.size() == 3) {
		check(overlay_parse_cue(entries[0], OverlayPreset::Legacy)
			      .effective_preset == OverlayPreset::Speaker &&
			      overlay_parse_cue(entries[1], OverlayPreset::Legacy).clear &&
			      overlay_parse_cue(entries[2], OverlayPreset::Legacy)
				      .hymn_visual_line_count == 2,
		      "single-file entries use the same shared cue parser");
	}
	freeTexts(entries);
	std::filesystem::remove(single_path);

	const auto first_path = writeFixture("cue-one.txt", "@preset quote\nText");
	const auto second_path = writeFixture("cue-two.txt", "@preset clear");
	char *first = os_quick_read_utf8_file(first_path.string().c_str());
	char *second = os_quick_read_utf8_file(second_path.string().c_str());
	check(first && second &&
		      overlay_parse_cue(first, OverlayPreset::Legacy)
			      .effective_preset == OverlayPreset::Quote &&
		      overlay_parse_cue(second, OverlayPreset::Legacy).clear,
	      "multiple-file input uses the same shared cue parser per file");
	bfree(first);
	bfree(second);
	std::filesystem::remove(first_path);
	std::filesystem::remove(second_path);

	obs_data_t *settings = obs_data_create();
	obs_data_array_t *slides = obs_data_array_create();
	for (const char *raw : {"@preset speaker\nName", "@preset clear"}) {
		obs_data_t *item = obs_data_create();
		obs_data_set_string(item, "value", raw);
		obs_data_array_push_back(slides, item);
		obs_data_release(item);
	}
	obs_data_set_array(settings, "texts", slides);
	obs_data_array_release(slides);
	obs_data_array_t *reloaded = obs_data_get_array(settings, "texts");
	check(obs_data_array_count(reloaded) == 2,
	      "source serialization retains Clear in normal index order");
	obs_data_t *saved_clear = obs_data_array_item(reloaded, 1);
	check(std::string(obs_data_get_string(saved_clear, "value")) ==
		      "@preset clear" &&
		      slideshow_next_index(0, obs_data_array_count(reloaded)) == 1 &&
		      slideshow_previous_index(0, obs_data_array_count(reloaded)) == 1,
	      "serialized Clear survives reload and Previous/Next navigation");
	obs_data_release(saved_clear);
	obs_data_array_release(reloaded);
	obs_data_release(settings);
}

void testCueTransitionDimensions()
{
	const std::vector<std::pair<const char *, const char *>> pairs = {
		{"@preset speaker\nName", "@preset clear"},
		{"@preset clear", "@preset quote\nText"},
		{"@preset quote\nText", "@preset clear"},
		{"@preset clear", "@preset hymn\nLine"},
		{"@preset hymn\nLine", "@preset hymn\nNext"},
		{"@preset hymn\nLine", "@preset clear"},
		{"@preset speaker\nName", "@preset quote\nText"},
		{"@preset quote\nText", "@preset hymn\nLine"},
	};
	for (const auto &pair : pairs) {
		const OverlayParsedCue from =
			overlay_parse_cue(pair.first, OverlayPreset::Legacy);
		const OverlayParsedCue to =
			overlay_parse_cue(pair.second, OverlayPreset::Legacy);
		const OverlayLayout from_layout = overlay_calculate_layout(
			from.effective_preset, {2560, 1440});
		const OverlayLayout to_layout = overlay_calculate_layout(
			to.effective_preset, {2560, 1440});
		check(overlay_cue_requires_full_canvas(from) &&
			      overlay_cue_requires_full_canvas(to) &&
			      from_layout.canvas.width == to_layout.canvas.width &&
			      from_layout.canvas.height == to_layout.canvas.height,
		      "every required mixed transition keeps stable canvas dimensions");
	}
	check(slideshow_next_index(1, 3) == 2,
	      "Clear participates in automatic index advancement instead of ending");
}

void testInheritedHymnBoundaryRegression()
{
	const auto path = writeFixture(
		"inherited-hymn-regression.txt",
		"David A. Bednar\n"
		"Of the Quorum of the Twelve Apostles\n\n"
		"@preset hymn\n"
		"His house shall there be reared,\n"
		"His glory to display,\n\n"
		"And people shall be gathered there\n"
		"To sing the songs of Zion.\n\n"
		"There is beauty all around\n"
		"When there's love at home.\n\n"
		"@preset clear\n");
	std::vector<char *> entries;
	load_text_from_file(entries, path.string().c_str());
	check(entries.size() == 5,
	      "reported inherited-Hymn fixture splits into five cues");
	if (entries.size() == 5) {
		check(std::string(entries[2]) ==
			      "And people shall be gathered there\n"
			      "To sing the songs of Zion.",
		      "default delimiter splitting does not inject the reported newline");
		std::vector<std::string> raw_entries;
		for (const char *entry : entries)
			raw_entries.emplace_back(entry);
		const std::vector<OverlayParsedCue> cues =
			overlay_resolve_cues(raw_entries, OverlayPreset::Speaker);
		const OverlayParsedCue &inherited = cues[2];
		check(inherited.effective_preset == OverlayPreset::HymnLyrics,
		      "an untagged cue after @preset hymn inherits Hymn");
	}
	freeTexts(entries);
	std::filesystem::remove(path);

	const OverlayParsedCue bounded = overlay_parse_cue(
		" \r\nAnd people shall be gathered there\r\n"
		"To sing the songs of Zion.\r\n\t",
		OverlayPreset::HymnLyrics);
	check(bounded.renderable_content ==
		      "And people shall be gathered there\n"
		      "To sing the songs of Zion.",
	      "renderable content removes only boundary-empty lines");
	check(bounded.hymn_visual_line_count == 2,
	      "boundary whitespace cannot become a visible Hymn line");
	const OverlayLayout layout = overlay_calculate_layout(
		OverlayPreset::HymnLyrics, {1920, 1080});
	const auto bounded_items = overlay_build_text_items(
		OverlayPreset::HymnLyrics, {bounded.renderable_content, {}},
		layout);
	check(countTextRole(bounded_items, OverlayTextRole::Lyrics) == 2,
	      "normalized inherited Hymn creates exactly two native lyric children");
}

void testSequentialPresetResolver()
{
	const std::vector<std::string> raw = {
		"David A. Bednar\nOf the Quorum of the Twelve Apostles",
		"@preset quote\nA quoted thought.\n— Attribution",
		"A second inherited quotation.",
		"@preset hymn\nFirst hymn line\nSecond hymn line",
		"Inherited hymn line one\nInherited hymn line two",
		"@preset clear",
		"content suppressed while Clear remains active",
		"@preset unknown\ncontent must not air",
		"still suppressed after the invalid directive",
		"@preset speaker\nA New Speaker\nA New Detail",
	};
	const std::vector<OverlayParsedCue> cues =
		overlay_resolve_cues(raw, OverlayPreset::Speaker);
	const std::vector<OverlayPreset> expected = {
		OverlayPreset::Speaker, OverlayPreset::Quote,
		OverlayPreset::Quote, OverlayPreset::HymnLyrics,
		OverlayPreset::HymnLyrics, OverlayPreset::Clear,
		OverlayPreset::Clear, OverlayPreset::Invalid,
		OverlayPreset::Clear, OverlayPreset::Speaker,
	};
	check(cues.size() == expected.size(),
	      "sequential resolver retains every navigable cue");
	for (size_t index = 0; index < cues.size() && index < expected.size();
	     ++index) {
		check(cues[index].effective_preset == expected[index],
		      "multiple switches resolve deterministically in slideshow order");
	}
	check(cues[0].effective_preset == OverlayPreset::Speaker,
	      "source-level preset applies before the first directive");
	check(cues[2].effective_preset == OverlayPreset::Quote,
	      "a valid directive persists to an untagged cue");
	check(cues[4].effective_preset == OverlayPreset::HymnLyrics,
	      "direct row selection observes the pre-resolved inherited preset");
	const size_t previous = slideshow_previous_index(5, cues.size());
	check(previous == 4 &&
		      cues[previous].effective_preset == OverlayPreset::HymnLyrics,
	      "Previous navigation uses the same resolved preset");
	const size_t looped = slideshow_next_index(cues.size() - 1, cues.size());
	check(looped == 0 &&
		      cues[looped].effective_preset == OverlayPreset::Speaker,
	      "looping restores the source-level starting preset");
	check(cues[6].clear && !cues[6].warning.empty(),
	      "Clear persists and suppresses untagged content with a warning");
	check(cues[7].validation == OverlayCueValidation::InvalidDirective &&
		      cues[8].effective_preset == OverlayPreset::Clear,
	      "an invalid directive does not mutate the last valid preset");

	const std::vector<OverlayParsedCue> missing = overlay_resolve_cues(
		{"@preset hymn\nLine", "@preset\nHidden", "Inherited line"},
		OverlayPreset::Speaker);
	check(missing[1].effective_preset == OverlayPreset::Invalid &&
		      missing[2].effective_preset == OverlayPreset::HymnLyrics,
	      "a missing directive name does not mutate the active preset");

	const std::vector<OverlayParsedCue> reloaded =
		overlay_resolve_cues(raw, OverlayPreset::Speaker);
	check(reloaded.size() == cues.size() &&
		      reloaded[4].effective_preset == cues[4].effective_preset &&
		      reloaded[8].effective_preset == cues[8].effective_preset,
	      "reload recomputes the same state from the beginning");

	const std::vector<OverlayParsedCue> no_directives = overlay_resolve_cues(
		{"First", "Second", "Third"}, OverlayPreset::Quote);
	check(std::all_of(no_directives.begin(), no_directives.end(),
			  [](const OverlayParsedCue &cue) {
				  return cue.effective_preset ==
					 OverlayPreset::Quote;
			  }),
	      "slideshows without directives preserve source-level behavior");
}

void testSequentialResolverInputModes()
{
	const std::vector<OverlayParsedCue> manual = overlay_resolve_cues(
		{"Manual speaker", "@preset hymn\nLine one\nLine two",
		 "Inherited one\nInherited two"},
		OverlayPreset::Speaker);
	check(manual[0].effective_preset == OverlayPreset::Speaker &&
		      manual[2].effective_preset == OverlayPreset::HymnLyrics,
	      "manual entries share persistent preset resolution");

	const auto custom_path = writeFixture(
		"persistent-custom.txt",
		"Initial\r\n*\r\n@PRESET HYMN\r\nOne\r\nTwo\r\n*\r\n"
		"  \r\nThree\r\nFour\r\n\t");
	std::vector<char *> custom_entries;
	load_text_from_file(custom_entries, custom_path.string().c_str(), "*");
	std::vector<std::string> custom_raw;
	for (const char *entry : custom_entries)
		custom_raw.emplace_back(entry);
	const auto custom =
		overlay_resolve_cues(custom_raw, OverlayPreset::Speaker);
	check(custom.size() == 3 &&
		      custom[2].effective_preset == OverlayPreset::HymnLyrics &&
		      custom[2].renderable_content == "Three\nFour" &&
		      custom[2].hymn_visual_line_count == 2,
	      "custom delimiter, CRLF, and cue-boundary whitespace resolve cleanly");
	freeTexts(custom_entries);
	std::filesystem::remove(custom_path);

	const auto multi_one = writeFixture(
		"persistent-one.txt", "@preset hymn\nFile one A\nFile one B\n");
	const auto multi_two = writeFixture(
		"persistent-two.txt", "\nFile two A\nFile two B\n\t\n");
	char *one = os_quick_read_utf8_file(multi_one.string().c_str());
	char *two = os_quick_read_utf8_file(multi_two.string().c_str());
	const auto multiple = overlay_resolve_cues(
		{one ? one : "", two ? two : ""}, OverlayPreset::Speaker);
	check(multiple.size() == 2 &&
		      multiple[1].effective_preset == OverlayPreset::HymnLyrics &&
		      multiple[1].renderable_content ==
			      "File two A\nFile two B" &&
		      multiple[1].hymn_visual_line_count == 2,
	      "multiple-file input inherits state and removes EOF boundary lines");
	bfree(one);
	bfree(two);
	std::filesystem::remove(multi_one);
	std::filesystem::remove(multi_two);
}

void testHymnLineCardinality()
{
	const OverlayLayout layout = overlay_calculate_layout(
		OverlayPreset::HymnLyrics, {1920, 1080});
	const OverlayParsedCue one = overlay_parse_cue(
		"\n\t\nOne centered line\n \n", OverlayPreset::HymnLyrics);
	const auto one_items = overlay_build_text_items(
		OverlayPreset::HymnLyrics, {one.renderable_content, {}}, layout);
	check(one.hymn_visual_line_count == 1 && one_items.size() == 1,
	      "one-line inherited Hymn creates exactly one lyric child");
	if (one_items.size() == 1) {
		const float item_center = one_items[0].bounds.y +
			one_items[0].bounds.height * 0.5f;
		const float safe_center =
			layout.primary_text.y + layout.primary_text.height * 0.5f;
		check(nearlyEqual(item_center, safe_center),
		      "one-line Hymn remains vertically centered");
	}

	const OverlayParsedCue two = overlay_parse_cue(
		" \nFirst visible line\nSecond visible line\n\t",
		OverlayPreset::HymnLyrics);
	const auto two_items = overlay_build_text_items(
		OverlayPreset::HymnLyrics, {two.renderable_content, {}}, layout);
	check(two.hymn_visual_line_count == 2 && two_items.size() == 2,
	      "two-line inherited Hymn creates exactly two lyric children");
	check(two.renderable_content ==
		      "First visible line\nSecond visible line",
	      "normalization preserves the intentional line break inside Hymn");
}

void testLegacyBackgroundSettings()
{
	obs_data_t *settings = obs_data_create();
	overlay_set_default_legacy_background(settings);
	LegacyBackgroundSettings background =
		overlay_legacy_background_from_settings(settings,
						OverlayPreset::Legacy);
	check(!background.enabled && background.color == 0x000000 &&
		      background.opacity_percent == 50 &&
		      nearlyEqual(overlay_legacy_background_alpha(background),
				  0.0f),
	      "Legacy background defaults disabled without changing old rendering");

	obs_data_set_bool(settings, S_LEGACY_BACKGROUND_ENABLED, true);
	obs_data_set_int(settings, S_LEGACY_BACKGROUND_COLOR, 0x005175);
	obs_data_set_int(settings, S_LEGACY_BACKGROUND_OPACITY, 0);
	background = overlay_legacy_background_from_settings(
		settings, OverlayPreset::Legacy);
	check(background.enabled && background.color == 0x005175 &&
		      nearlyEqual(overlay_legacy_background_alpha(background),
				  0.0f),
	      "enabled zero-opacity Legacy background is fully transparent");
	obs_data_set_int(settings, S_LEGACY_BACKGROUND_OPACITY, 100);
	background = overlay_legacy_background_from_settings(
		settings, OverlayPreset::Legacy);
	check(background.opacity_percent == 100 &&
		      nearlyEqual(overlay_legacy_background_alpha(background),
				  1.0f),
	      "full-opacity Legacy background is fully opaque");
	obs_data_set_int(settings, S_LEGACY_BACKGROUND_OPACITY, -25);
	check(overlay_legacy_background_from_settings(
		      settings, OverlayPreset::Legacy)
		      .opacity_percent == 0,
	      "Legacy background opacity clamps below zero");
	obs_data_set_int(settings, S_LEGACY_BACKGROUND_OPACITY, 150);
	check(overlay_legacy_background_from_settings(
		      settings, OverlayPreset::Legacy)
		      .opacity_percent == 100,
	      "Legacy background opacity clamps above one hundred");

	const LegacyBackgroundSettings modern =
		overlay_legacy_background_from_settings(settings,
						OverlayPreset::Speaker);
	check(!modern.enabled && modern.color == 0 &&
		      modern.opacity_percent == 0,
	      "Legacy background settings never apply to modern cues");

	obs_data_set_int(settings, S_LEGACY_BACKGROUND_OPACITY, 63);
	const char *json = obs_data_get_json(settings);
	obs_data_t *reloaded = obs_data_create_from_json(json);
	const LegacyBackgroundSettings persisted =
		overlay_legacy_background_from_settings(reloaded,
						OverlayPreset::Legacy);
	check(persisted.enabled && persisted.color == 0x005175 &&
		      persisted.opacity_percent == 63,
	      "Legacy background color and opacity survive serialization/reload");
	obs_data_release(reloaded);
	obs_data_release(settings);
}

void testReadmeMixedExample()
{
	const std::filesystem::path path =
		std::filesystem::path(TEST_PROJECT_DIR) / "tests" / "fixtures" /
		"readme-mixed-example.txt";
	std::vector<char *> entries;
	load_text_from_file(entries, path.string().c_str());
	std::vector<std::string> raw;
	for (const char *entry : entries)
		raw.emplace_back(entry);
	const auto cues = overlay_resolve_cues(raw, OverlayPreset::Speaker);
	const std::vector<OverlayPreset> expected = {
		OverlayPreset::Speaker, OverlayPreset::Clear, OverlayPreset::Quote,
		OverlayPreset::Clear, OverlayPreset::HymnLyrics,
		OverlayPreset::HymnLyrics, OverlayPreset::HymnLyrics,
		OverlayPreset::Clear,
	};
	check(cues.size() == expected.size(),
	      "README mixed example parses into eight documented cues");
	for (size_t index = 0; index < cues.size() && index < expected.size();
	     ++index) {
		check(cues[index].effective_preset == expected[index],
		      "README mixed example resolves to its documented preset sequence");
	}
	check(cues.size() >= 7 && cues[5].hymn_visual_line_count == 2 &&
		      cues[6].hymn_visual_line_count == 2,
	      "README inherited Hymn cues contain exactly two visible lines");
	freeTexts(entries);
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
	testOverlayPresetCompatibility();
	testOverlayContentInterpretation();
	testOverlayLayouts();
	testOverlayTypographyScales();
	testLowerThirdFade();
	testRuntimeQuoteWrapping();
	testSpeakerDetailFitting();
	testOverlayFallbackAndEmptySlides();
	testCueDirectiveParsing();
	testCuePresetContent();
	testCueInputModesAndPersistence();
	testCueTransitionDimensions();
	testInheritedHymnBoundaryRegression();
	testSequentialPresetResolver();
	testSequentialResolverInputModes();
	testHymnLineCardinality();
	testLegacyBackgroundSettings();
	testReadmeMixedExample();

	if (failures != 0) {
		std::cerr << failures << " test assertion(s) failed\n";
		return 1;
	}

	std::cout << "All parser and slideshow state assertions passed\n";
	return 0;
}
