#pragma once

#include "overlay-preset.h"

#include <cstddef>
#include <string>
#include <vector>

enum class OverlayCueValidation : uint8_t {
	Valid,
	HymnTooManyLines,
	InvalidDirective,
};

struct OverlayParsedCue {
	std::string raw_text;
	bool directive_present;
	bool directive_valid;
	std::string directive_value;
	OverlayPreset effective_preset;
	std::string renderable_content;
	std::string speaker_name;
	std::string speaker_detail;
	std::string quote_text;
	std::string quote_attribution;
	size_t hymn_visual_line_count;
	bool clear;
	OverlayCueValidation validation;
	std::string dock_label;
	std::string warning;
};

OverlayParsedCue overlay_parse_cue(const std::string &raw_text,
				   OverlayPreset source_preset);
OverlayParsedCue overlay_resolve_cue(const std::string &raw_text,
				     OverlayPreset &active_preset);
std::vector<OverlayParsedCue>
overlay_resolve_cues(const std::vector<std::string> &raw_texts,
			     OverlayPreset source_preset);
bool overlay_cue_requires_full_canvas(const OverlayParsedCue &cue);
