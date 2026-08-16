#include "overlay-cue.h"

#include <algorithm>
#include <cctype>
#include <vector>

namespace {

std::string trim(const std::string &value)
{
	const char *whitespace = " \t\r\n";
	const size_t start = value.find_first_not_of(whitespace);
	if (start == std::string::npos)
		return {};
	const size_t end = value.find_last_not_of(whitespace);
	return value.substr(start, end - start + 1);
}

std::string lowercase(std::string value)
{
	std::transform(value.begin(), value.end(), value.begin(),
		       [](unsigned char ch) { return (char)std::tolower(ch); });
	return value;
}

std::vector<std::string> splitLines(const std::string &text)
{
	std::vector<std::string> lines;
	std::string line;
	for (size_t i = 0; i < text.size(); ++i) {
		const char ch = text[i];
		if (ch == '\r' || ch == '\n') {
			if (ch == '\r' && i + 1 < text.size() &&
			    text[i + 1] == '\n')
				++i;
			lines.push_back(line);
			line.clear();
		} else {
			line.push_back(ch);
		}
	}
	lines.push_back(line);
	return lines;
}

std::string joinLines(const std::vector<std::string> &lines, size_t begin,
		      size_t end)
{
	std::string result;
	for (size_t index = begin; index < end; ++index) {
		if (!result.empty())
			result.push_back('\n');
		result += lines[index];
	}
	return result;
}

std::string normalizeBoundaries(const std::vector<std::string> &lines,
				 size_t begin)
{
	while (begin < lines.size() && trim(lines[begin]).empty())
		++begin;
	size_t end = lines.size();
	while (end > begin && trim(lines[end - 1]).empty())
		--end;
	return joinLines(lines, begin, end);
}

std::string oneLine(const std::string &text)
{
	std::string result;
	for (const std::string &line : splitLines(text)) {
		const std::string value = trim(line);
		if (value.empty())
			continue;
		if (!result.empty())
			result.push_back(' ');
		result += value;
	}
	return result;
}

std::string excerpt(const std::string &text)
{
	const std::string value = oneLine(text);
	constexpr size_t maximum_codepoints = 28;
	size_t codepoints = 0;
	size_t byte_offset = 0;
	while (byte_offset < value.size() && codepoints < maximum_codepoints) {
		++byte_offset;
		while (byte_offset < value.size() &&
		       (static_cast<unsigned char>(value[byte_offset]) & 0xC0U) ==
			       0x80U)
			++byte_offset;
		++codepoints;
	}
	if (byte_offset < value.size()) {
		std::string shortened = value.substr(0, byte_offset);
		shortened.append("\xE2\x80\xA6");
		return shortened;
	}
	return value;
}

bool beginsWithPresetDirective(const std::string &line,
			       std::string &directive_value)
{
	const std::string value = trim(line);
	constexpr const char *prefix = "@preset";
	constexpr size_t prefix_length = 7;
	if (value.size() < prefix_length ||
	    lowercase(value.substr(0, prefix_length)) != prefix)
		return false;
	if (value.size() > prefix_length &&
	    !std::isspace(static_cast<unsigned char>(value[prefix_length])))
		return false;
	directive_value = trim(value.substr(prefix_length));
	return true;
}

std::string firstVisibleLine(const std::string &text)
{
	for (const std::string &line : splitLines(text)) {
		const std::string value = trim(line);
		if (!value.empty())
			return value;
	}
	return {};
}

} // namespace

OverlayParsedCue overlay_parse_cue(const std::string &raw_text,
				   OverlayPreset source_preset)
{
	OverlayParsedCue cue = {};
	cue.raw_text = raw_text;
	cue.effective_preset = source_preset;
	cue.validation = OverlayCueValidation::Valid;

	const std::vector<std::string> lines = splitLines(raw_text);
	cue.renderable_content = normalizeBoundaries(lines, 0);
	size_t first_nonempty = lines.size();
	for (size_t index = 0; index < lines.size(); ++index) {
		if (!trim(lines[index]).empty()) {
			first_nonempty = index;
			break;
		}
	}

	std::string directive_value;
	if (first_nonempty < lines.size() &&
	    beginsWithPresetDirective(lines[first_nonempty], directive_value)) {
		cue.directive_present = true;
		cue.directive_value = directive_value;
		cue.renderable_content =
			normalizeBoundaries(lines, first_nonempty + 1);
		const std::string preset = lowercase(directive_value);
		if (preset == "speaker") {
			cue.effective_preset = OverlayPreset::Speaker;
			cue.directive_valid = true;
		} else if (preset == "quote") {
			cue.effective_preset = OverlayPreset::Quote;
			cue.directive_valid = true;
		} else if (preset == "hymn") {
			cue.effective_preset = OverlayPreset::HymnLyrics;
			cue.directive_valid = true;
		} else if (preset == "clear") {
			cue.effective_preset = OverlayPreset::Clear;
			cue.directive_valid = true;
			cue.clear = true;
		} else {
			cue.effective_preset = OverlayPreset::Invalid;
			cue.renderable_content.clear();
			cue.validation = OverlayCueValidation::InvalidDirective;
			const std::string invalid_name = directive_value.empty()
				? "missing"
				: directive_value;
			cue.dock_label = "Invalid preset \xE2\x80\x94 ";
			cue.dock_label.append(invalid_name);
			if (directive_value.empty()) {
				cue.warning =
					"Invalid @preset directive: missing preset name";
			} else {
				cue.warning =
					"Invalid @preset directive preset name: ";
				cue.warning.append(directive_value);
			}
			return cue;
		}
	}

	if (cue.effective_preset == OverlayPreset::Speaker) {
		const OverlayContent content = overlay_interpret_content(
			OverlayPreset::Speaker, cue.renderable_content);
		cue.speaker_name = content.primary;
		cue.speaker_detail = content.secondary;
		cue.dock_label = "Speaker \xE2\x80\x94 ";
		cue.dock_label.append(excerpt(cue.speaker_name));
	} else if (cue.effective_preset == OverlayPreset::Quote) {
		const OverlayContent content = overlay_interpret_content(
			OverlayPreset::Quote, cue.renderable_content);
		cue.quote_text = content.primary;
		cue.quote_attribution = content.secondary;
		cue.dock_label = "Quote \xE2\x80\x94 ";
		cue.dock_label.append(excerpt(cue.quote_text));
	} else if (cue.effective_preset == OverlayPreset::HymnLyrics) {
		for (const std::string &line : splitLines(cue.renderable_content)) {
			if (!trim(line).empty())
				++cue.hymn_visual_line_count;
		}
		if (cue.hymn_visual_line_count > 2) {
			cue.validation = OverlayCueValidation::HymnTooManyLines;
			cue.warning =
				"Hymn cue has more than two visible lyric lines; split the lyrics into another slide";
			cue.dock_label =
				"Hymn warning \xE2\x80\x94 split into two slides";
		} else {
			cue.dock_label = "Hymn \xE2\x80\x94 ";
			cue.dock_label.append(
				excerpt(firstVisibleLine(cue.renderable_content)));
		}
	} else if (cue.effective_preset == OverlayPreset::Clear) {
		cue.clear = true;
		if (!cue.renderable_content.empty()) {
			cue.warning = cue.directive_present
				? "Clear directive content will not be displayed; switch presets before adding text"
				: "Clear cue content will not be displayed until another preset directive";
		}
		cue.renderable_content.clear();
		cue.dock_label = "Clear";
	} else {
		cue.dock_label = raw_text;
	}

	return cue;
}

OverlayParsedCue overlay_resolve_cue(const std::string &raw_text,
				     OverlayPreset &active_preset)
{
	OverlayParsedCue cue = overlay_parse_cue(raw_text, active_preset);
	if (cue.directive_valid)
		active_preset = cue.effective_preset;
	return cue;
}

std::vector<OverlayParsedCue>
overlay_resolve_cues(const std::vector<std::string> &raw_texts,
			     OverlayPreset source_preset)
{
	std::vector<OverlayParsedCue> cues;
	cues.reserve(raw_texts.size());
	OverlayPreset active_preset = source_preset;
	for (const std::string &raw_text : raw_texts)
		cues.push_back(overlay_resolve_cue(raw_text, active_preset));
	return cues;
}

bool overlay_cue_requires_full_canvas(const OverlayParsedCue &cue)
{
	return cue.effective_preset != OverlayPreset::Legacy;
}
