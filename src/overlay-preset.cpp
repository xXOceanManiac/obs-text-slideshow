#include "overlay-preset.h"

#include <obs.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>

namespace {

float clampf(float value, float minimum, float maximum)
{
	return std::max(minimum, std::min(value, maximum));
}

OverlayRect makeRect(float x, float y, float width, float height,
		     OverlayCanvas canvas)
{
	const float canvas_width = static_cast<float>(canvas.width);
	const float canvas_height = static_cast<float>(canvas.height);
	x = clampf(x, 0.0f, canvas_width);
	y = clampf(y, 0.0f, canvas_height);
	width = clampf(width, 0.0f, canvas_width - x);
	height = clampf(height, 0.0f, canvas_height - y);
	return {x, y, width, height};
}

std::string trim(const std::string &value)
{
	const char *whitespace = " \t\r\n";
	const size_t start = value.find_first_not_of(whitespace);
	if (start == std::string::npos)
		return {};
	const size_t end = value.find_last_not_of(whitespace);
	return value.substr(start, end - start + 1);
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
	for (size_t i = begin; i < end; ++i) {
		if (!result.empty())
			result.push_back('\n');
		result += lines[i];
	}
	return result;
}

bool isAttribution(const std::string &line)
{
	const std::string value = trim(line);
	return value.rfind("--", 0) == 0 ||
	       value.rfind("\xE2\x80\x93", 0) == 0 ||
	       value.rfind("\xE2\x80\x94", 0) == 0;
}

size_t estimatedCharacters(const OverlayRect &rect, float font_size,
			   float width_estimate)
{
	const float character_width =
		std::max(1.0f, font_size * width_estimate);
	const float estimate = std::floor(rect.width / character_width);
	return static_cast<size_t>(clampf(estimate, 8.0f, 160.0f));
}

size_t utf8CodepointCount(const std::string &value)
{
	size_t count = 0;
	for (const unsigned char ch : value) {
		if ((ch & 0xC0U) != 0x80U)
			++count;
	}
	return count;
}

void wrapParagraph(const std::string &paragraph, size_t maximum_characters,
		   bool balance_lines, std::vector<std::string> &lines)
{
	const std::string value = trim(paragraph);
	if (value.empty()) {
		lines.emplace_back();
		return;
	}

	std::vector<std::string> words;
	size_t position = 0;
	while (position < value.size()) {
		const size_t word_start = value.find_first_not_of(" \t", position);
		if (word_start == std::string::npos)
			break;
		const size_t word_end = value.find_first_of(" \t", word_start);
		const std::string word = value.substr(
			word_start, word_end == std::string::npos
					    ? std::string::npos
					    : word_end - word_start);

		words.push_back(word);

		if (word_end == std::string::npos)
			break;
		position = word_end + 1;
	}

	if (words.empty())
		return;
	if (!balance_lines) {
		std::string current;
		for (const std::string &word : words) {
			const size_t candidate_length = utf8CodepointCount(current) +
				(current.empty() ? 0 : 1) + utf8CodepointCount(word);
			if (!current.empty() &&
			    candidate_length > maximum_characters) {
				lines.push_back(current);
				current.clear();
			}
			if (!current.empty())
				current.push_back(' ');
			current += word;
		}
		if (!current.empty())
			lines.push_back(current);
		return;
	}

	size_t total_characters = words.size() - 1;
	for (const std::string &word : words)
		total_characters += utf8CodepointCount(word);
	const size_t line_count = std::min(
		words.size(), std::max<size_t>(
			1, (total_characters + maximum_characters - 1) /
				   maximum_characters));

	size_t word_index = 0;
	for (size_t line_index = 0; line_index < line_count; ++line_index) {
		const size_t lines_remaining = line_count - line_index;
		size_t characters_remaining = words.size() - word_index - 1;
		for (size_t index = word_index; index < words.size(); ++index)
			characters_remaining += utf8CodepointCount(words[index]);
		const size_t target = (characters_remaining + lines_remaining - 1) /
				      lines_remaining;

		std::string current;
		while (word_index < words.size()) {
			const std::string &word = words[word_index];
			const size_t current_length = utf8CodepointCount(current);
			const size_t candidate_length = current_length +
				(current.empty() ? 0 : 1) + utf8CodepointCount(word);
			const size_t words_after = words.size() - word_index - 1;
			if (!current.empty() && lines_remaining > 1 &&
			    words_after >= lines_remaining - 1) {
				const size_t current_distance = current_length > target
					? current_length - target
					: target - current_length;
				const size_t candidate_distance =
					candidate_length > target
						? candidate_length - target
						: target - candidate_length;
				if (candidate_length > maximum_characters ||
				    candidate_distance > current_distance)
					break;
			}
			if (!current.empty())
				current.push_back(' ');
			current += word;
			++word_index;
		}
		if (!current.empty())
			lines.push_back(current);
	}
}

std::vector<std::string> wrapText(const std::string &text,
				  size_t maximum_characters,
				  bool balance_lines)
{
	std::vector<std::string> result;
	if (text.empty())
		return result;
	for (const std::string &line : splitLines(text))
		wrapParagraph(line, maximum_characters, balance_lines, result);
	return result;
}

std::string collapseWhitespace(const std::string &text)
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

struct WrappedBlock {
	std::vector<std::string> lines;
	float font_size;
	float line_spacing;

	float height() const
	{
		return static_cast<float>(lines.size()) * font_size *
		       line_spacing;
	}
};

WrappedBlock buildWrappedBlock(const std::string &text,
			       const OverlayRect &bounds, float target_font_size,
			       float minimum_font_size, float width_estimate,
			       float line_spacing, bool balance_lines,
			       bool preserve_line_breaks, float maximum_height)
{
	const std::string flow_text =
		preserve_line_breaks ? text : collapseWhitespace(text);
	if (trim(flow_text).empty())
		return {{}, target_font_size, line_spacing};

	float font_size = target_font_size;
	for (;;) {
		std::vector<std::string> lines = wrapText(
			flow_text,
			estimatedCharacters(bounds, font_size, width_estimate),
			balance_lines);
		WrappedBlock result = {
			std::move(lines), font_size, line_spacing};
		if (result.height() <= maximum_height ||
		    font_size <= minimum_font_size)
			return result;
		font_size = std::max(minimum_font_size, font_size - 0.5f);
	}
}

OverlayTextItem makeBlockItem(const WrappedBlock &block,
			      OverlayTextRole role,
			      OverlayTextAlignment alignment,
			      OverlayFontWeight weight, float x, float y,
			      float width)
{
	return {joinLines(block.lines, 0, block.lines.size()), role, alignment,
		weight, {x, y, width, block.height()}, block.font_size};
}

float fittedSingleLineFont(const std::string &text, float width,
			   float target_font_size, float minimum_font_size,
			   float width_estimate)
{
	const float estimated_width = static_cast<float>(
		utf8CodepointCount(trim(text))) * target_font_size *
		width_estimate;
	const float fitted_font = estimated_width > 0.0f
		? target_font_size * width / estimated_width
		: target_font_size;
	return std::clamp(fitted_font, minimum_font_size, target_font_size);
}

} // namespace

OverlayPreset overlay_preset_from_name(const char *name)
{
	if (!name)
		return OverlayPreset::Legacy;
	if (std::strcmp(name, OVERLAY_PRESET_HYMN_LYRICS) == 0)
		return OverlayPreset::HymnLyrics;
	if (std::strcmp(name, OVERLAY_PRESET_SPEAKER) == 0)
		return OverlayPreset::Speaker;
	if (std::strcmp(name, OVERLAY_PRESET_QUOTE) == 0)
		return OverlayPreset::Quote;
	return OverlayPreset::Legacy;
}

OverlayPreset overlay_preset_from_settings(obs_data_t *settings)
{
	return settings ? overlay_preset_from_name(
				  obs_data_get_string(settings, S_OVERLAY_PRESET))
			: OverlayPreset::Legacy;
}

const char *overlay_preset_name(OverlayPreset preset)
{
	switch (preset) {
	case OverlayPreset::HymnLyrics:
		return OVERLAY_PRESET_HYMN_LYRICS;
	case OverlayPreset::Speaker:
		return OVERLAY_PRESET_SPEAKER;
	case OverlayPreset::Quote:
		return OVERLAY_PRESET_QUOTE;
	case OverlayPreset::Clear:
		return "clear";
	case OverlayPreset::Invalid:
		return "invalid";
	case OverlayPreset::Legacy:
	default:
		return OVERLAY_PRESET_LEGACY;
	}
}

bool overlay_preset_is_modern(OverlayPreset preset)
{
	return preset != OverlayPreset::Legacy;
}

void overlay_set_default_preset(obs_data_t *settings)
{
	if (settings)
		obs_data_set_default_string(settings, S_OVERLAY_PRESET,
					    OVERLAY_PRESET_LEGACY);
}

void overlay_set_default_legacy_background(obs_data_t *settings)
{
	if (!settings)
		return;
	obs_data_set_default_bool(settings, S_LEGACY_BACKGROUND_ENABLED, false);
	obs_data_set_default_int(settings, S_LEGACY_BACKGROUND_COLOR, 0x000000);
	obs_data_set_default_int(settings, S_LEGACY_BACKGROUND_OPACITY, 50);
}

LegacyBackgroundSettings
overlay_legacy_background_from_settings(obs_data_t *settings,
					OverlayPreset preset)
{
	LegacyBackgroundSettings background = {};
	if (!settings || preset != OverlayPreset::Legacy)
		return background;
	background.enabled =
		obs_data_get_bool(settings, S_LEGACY_BACKGROUND_ENABLED);
	background.color = static_cast<uint32_t>(
		obs_data_get_int(settings, S_LEGACY_BACKGROUND_COLOR)) &
		0x00FFFFFFU;
	const long long opacity =
		obs_data_get_int(settings, S_LEGACY_BACKGROUND_OPACITY);
	background.opacity_percent = static_cast<uint8_t>(
		std::clamp(opacity, 0LL, 100LL));
	return background;
}

float overlay_legacy_background_alpha(
	const LegacyBackgroundSettings &background)
{
	return background.enabled
		? static_cast<float>(background.opacity_percent) / 100.0f
		: 0.0f;
}

OverlayCanvas overlay_resolve_canvas(uint32_t width, uint32_t height)
{
	if (width == 0 || height == 0)
		return {overlay_style::FALLBACK_CANVAS_WIDTH,
			overlay_style::FALLBACK_CANVAS_HEIGHT};
	return {width, height};
}

OverlayCanvas overlay_current_canvas()
{
	obs_video_info video_info = {};
	if (obs_get_video_info(&video_info))
		return overlay_resolve_canvas(video_info.base_width,
					      video_info.base_height);
	return overlay_resolve_canvas(0, 0);
}

OverlayLayout overlay_calculate_layout(OverlayPreset preset,
				       OverlayCanvas canvas)
{
	canvas = overlay_resolve_canvas(canvas.width, canvas.height);
	const float width = static_cast<float>(canvas.width);
	const float height = static_cast<float>(canvas.height);
	OverlayLayout layout = {preset, canvas, {}, {}, {}, {}, width, width,
				width, width, 0.0f};

	if (preset == OverlayPreset::Legacy || preset == OverlayPreset::Clear ||
	    preset == OverlayPreset::Invalid)
		return layout;

	if (preset == OverlayPreset::HymnLyrics) {
		const float banner_height =
			height * overlay_style::HYMN_BANNER_HEIGHT;
		layout.banner = makeRect(0.0f, height - banner_height, width,
					 banner_height, canvas);
		layout.side_fade_width =
			width * overlay_style::HYMN_SIDE_FADE_WIDTH;
		const float horizontal_margin =
			width * overlay_style::HYMN_HORIZONTAL_SAFE_MARGIN;
		const float vertical_margin = banner_height *
					      overlay_style::HYMN_VERTICAL_SAFE_MARGIN;
		layout.text_safe = makeRect(
			horizontal_margin, layout.banner.y + vertical_margin,
			width - horizontal_margin * 2.0f,
			banner_height - vertical_margin * 2.0f, canvas);
		layout.primary_text = layout.text_safe;
		return layout;
	}

	const float banner_height =
		height * overlay_style::LOWER_THIRD_HEIGHT;
	layout.banner =
		makeRect(0.0f, height - banner_height, width, banner_height,
			 canvas);
	layout.fade_inner_top_x =
		width * overlay_style::LOWER_THIRD_FADE_INNER_TOP;
	layout.fade_outer_top_x =
		width * overlay_style::LOWER_THIRD_FADE_OUTER_TOP;
	layout.fade_inner_bottom_x =
		width * overlay_style::LOWER_THIRD_FADE_INNER_BOTTOM;
	layout.fade_outer_bottom_x =
		width * overlay_style::LOWER_THIRD_FADE_OUTER_BOTTOM;
	const float safe_left =
		width * overlay_style::LOWER_THIRD_TEXT_LEFT;
	const float safe_right = width *
		(preset == OverlayPreset::Quote
			 ? overlay_style::QUOTE_TEXT_RIGHT
			 : overlay_style::SPEAKER_TEXT_RIGHT);
	const float safe_top = layout.banner.y +
		banner_height * overlay_style::LOWER_THIRD_TEXT_TOP_PADDING;
	const float safe_bottom = height -
		banner_height * overlay_style::LOWER_THIRD_TEXT_BOTTOM_PADDING;
	layout.text_safe = makeRect(safe_left, safe_top,
				    safe_right - safe_left,
				    safe_bottom - safe_top, canvas);

	if (preset == OverlayPreset::Speaker) {
		layout.primary_text = makeRect(
			layout.text_safe.x, layout.text_safe.y,
			layout.text_safe.width, layout.text_safe.height * 0.32f,
			canvas);
		layout.secondary_text = makeRect(
			layout.text_safe.x,
			layout.text_safe.y + layout.text_safe.height * 0.40f,
			layout.text_safe.width, layout.text_safe.height * 0.48f,
			canvas);
	} else {
		layout.primary_text = makeRect(
			layout.text_safe.x, layout.text_safe.y,
			layout.text_safe.width, layout.text_safe.height * 0.72f,
			canvas);
		layout.secondary_text = makeRect(
			layout.text_safe.x,
			layout.text_safe.y + layout.text_safe.height * 0.78f,
			layout.text_safe.width, layout.text_safe.height * 0.18f,
			canvas);
	}

	return layout;
}

bool overlay_rect_inside_canvas(const OverlayRect &rect, OverlayCanvas canvas)
{
	const float epsilon = 0.01f;
	return rect.x >= -epsilon && rect.y >= -epsilon &&
	       rect.width >= -epsilon && rect.height >= -epsilon &&
	       rect.x + rect.width <= static_cast<float>(canvas.width) + epsilon &&
	       rect.y + rect.height <= static_cast<float>(canvas.height) + epsilon;
}

float overlay_hymn_opacity_at(const OverlayLayout &layout, float canvas_x)
{
	if (layout.preset != OverlayPreset::HymnLyrics ||
	    layout.side_fade_width <= 0.0f)
		return 0.0f;

	const float left = layout.banner.x;
	const float right = layout.banner.x + layout.banner.width;
	if (canvas_x <= left || canvas_x >= right)
		return 0.0f;

	const float edge_distance =
		std::min(canvas_x - left, right - canvas_x);
	const float progress =
		clampf(edge_distance / layout.side_fade_width, 0.0f, 1.0f);
	const float smooth_progress =
		progress * progress * (3.0f - 2.0f * progress);
	return overlay_style::HYMN_BANNER_OPACITY * smooth_progress;
}

float overlay_lower_third_fade_inner_x(const OverlayLayout &layout,
				       float normalized_y)
{
	const float progress = clampf(normalized_y, 0.0f, 1.0f);
	return layout.fade_inner_top_x +
	       (layout.fade_inner_bottom_x - layout.fade_inner_top_x) * progress;
}

float overlay_lower_third_fade_outer_x(const OverlayLayout &layout,
				       float normalized_y)
{
	const float progress = clampf(normalized_y, 0.0f, 1.0f);
	return layout.fade_outer_top_x +
	       (layout.fade_outer_bottom_x - layout.fade_outer_top_x) * progress;
}

float overlay_lower_third_opacity_at(const OverlayLayout &layout,
				     float canvas_x, float normalized_y)
{
	if (layout.preset != OverlayPreset::Speaker &&
	    layout.preset != OverlayPreset::Quote)
		return 0.0f;
	const float inner =
		overlay_lower_third_fade_inner_x(layout, normalized_y);
	const float outer =
		overlay_lower_third_fade_outer_x(layout, normalized_y);
	if (canvas_x <= inner)
		return overlay_style::LOWER_THIRD_BANNER_OPACITY;
	if (canvas_x >= outer || outer <= inner)
		return 0.0f;
	const float progress = (canvas_x - inner) / (outer - inner);
	const float smooth_progress =
		progress * progress * (3.0f - 2.0f * progress);
	return overlay_style::LOWER_THIRD_BANNER_OPACITY *
	       (1.0f - smooth_progress);
}

OverlayContent overlay_interpret_content(OverlayPreset preset,
					 const std::string &slide_text)
{
	OverlayContent content = {slide_text, {}};
	if (preset == OverlayPreset::Speaker) {
		content = {};
		for (const std::string &line : splitLines(slide_text)) {
			const std::string value = trim(line);
			if (value.empty())
				continue;
			if (content.primary.empty()) {
				content.primary = value;
			} else {
				if (!content.secondary.empty())
					content.secondary.push_back('\n');
				content.secondary += value;
			}
		}
	} else if (preset == OverlayPreset::Quote) {
		const std::vector<std::string> lines = splitLines(slide_text);
		size_t final_nonempty = lines.size();
		for (size_t i = lines.size(); i > 0; --i) {
			if (!trim(lines[i - 1]).empty()) {
				final_nonempty = i - 1;
				break;
			}
		}
		if (final_nonempty < lines.size() &&
		    isAttribution(lines[final_nonempty])) {
			size_t quote_end = final_nonempty;
			while (quote_end > 0 && trim(lines[quote_end - 1]).empty())
				--quote_end;
			content.primary = joinLines(lines, 0, quote_end);
			content.secondary = trim(lines[final_nonempty]);
		}
	}
	return content;
}

std::vector<OverlayTextItem>
overlay_build_text_items(OverlayPreset preset, const OverlayContent &content,
			 OverlayLayout layout)
{
	std::vector<OverlayTextItem> items;
	const float canvas_height = static_cast<float>(layout.canvas.height);

	if (preset == OverlayPreset::HymnLyrics) {
		const WrappedBlock lyrics = buildWrappedBlock(
			content.primary, layout.primary_text,
			canvas_height * overlay_style::HYMN_FONT_SCALE,
			canvas_height * overlay_style::HYMN_MIN_FONT_SCALE,
			overlay_style::HYMN_FONT_WIDTH_ESTIMATE,
			overlay_style::HYMN_LINE_SPACING, false, true,
			layout.primary_text.height);
		const float start_y = layout.primary_text.y +
			(layout.primary_text.height - lyrics.height()) * 0.5f;
		const float line_height =
			lyrics.font_size * lyrics.line_spacing;
		for (size_t index = 0; index < lyrics.lines.size(); ++index) {
			if (lyrics.lines[index].empty())
				continue;
			items.push_back({
				lyrics.lines[index], OverlayTextRole::Lyrics,
				OverlayTextAlignment::Center,
				OverlayFontWeight::Medium,
				{layout.primary_text.x,
				 start_y + line_height * static_cast<float>(index),
				 layout.primary_text.width, line_height},
				lyrics.font_size,
			});
		}
	} else if (preset == OverlayPreset::Speaker) {
		const float name_target =
			canvas_height * overlay_style::SPEAKER_NAME_FONT_SCALE;
		const float name_minimum = canvas_height *
			overlay_style::SPEAKER_NAME_MIN_FONT_SCALE;
		const float name_font = fittedSingleLineFont(
			content.primary, layout.text_safe.width, name_target,
			name_minimum,
			overlay_style::SPEAKER_NAME_FONT_WIDTH_ESTIMATE);
		const WrappedBlock name = buildWrappedBlock(
			content.primary, layout.text_safe, name_font, name_minimum,
			overlay_style::SPEAKER_NAME_FONT_WIDTH_ESTIMATE,
			overlay_style::SPEAKER_NAME_LINE_SPACING, false, true,
			layout.text_safe.height);

		const WrappedBlock detail = [&]() {
			if (trim(content.secondary).empty())
				return WrappedBlock{
					{}, 0.0f,
					overlay_style::LOWER_THIRD_LINE_SPACING};
			const float detail_target = canvas_height *
				overlay_style::SPEAKER_DETAIL_FONT_SCALE;
			const float detail_minimum = canvas_height *
				overlay_style::
					SPEAKER_DETAIL_MIN_SINGLE_LINE_SCALE;
			const bool single_semantic_line =
				splitLines(content.secondary).size() == 1;
			const float fitted = fittedSingleLineFont(
				content.secondary, layout.text_safe.width,
				detail_target, detail_minimum,
				overlay_style::
					SPEAKER_DETAIL_FONT_WIDTH_ESTIMATE);
			const float detail_font = single_semantic_line
				? fitted
				: detail_target;
			return buildWrappedBlock(
				content.secondary, layout.text_safe, detail_font,
				detail_minimum,
				overlay_style::
					SPEAKER_DETAIL_FONT_WIDTH_ESTIMATE,
				overlay_style::LOWER_THIRD_LINE_SPACING, false,
				true, layout.text_safe.height - name.height());
		}();

		const float gap = detail.lines.empty()
			? 0.0f
			: canvas_height *
				  overlay_style::SPEAKER_BLOCK_GAP_SCALE;
		const float group_height = name.height() + gap + detail.height();
		float y = layout.text_safe.y +
			  (layout.text_safe.height - group_height) * 0.5f;
		if (!name.lines.empty()) {
			items.push_back(makeBlockItem(
				name, OverlayTextRole::Primary,
				OverlayTextAlignment::Left,
				OverlayFontWeight::Semibold, layout.text_safe.x, y,
				layout.text_safe.width));
			y += name.height() + gap;
		}
		if (!detail.lines.empty())
			items.push_back(makeBlockItem(
				detail, OverlayTextRole::Secondary,
				OverlayTextAlignment::Left,
				OverlayFontWeight::Regular, layout.text_safe.x, y,
				layout.text_safe.width));
	} else if (preset == OverlayPreset::Quote) {
		WrappedBlock attribution = buildWrappedBlock(
			content.secondary, layout.text_safe,
			canvas_height *
				overlay_style::QUOTE_ATTRIBUTION_FONT_SCALE,
			canvas_height *
				overlay_style::QUOTE_ATTRIBUTION_FONT_SCALE,
			overlay_style::QUOTE_FONT_WIDTH_ESTIMATE,
			overlay_style::LOWER_THIRD_LINE_SPACING, false, false,
			layout.text_safe.height);
		const float gap = attribution.lines.empty()
			? 0.0f
			: canvas_height *
				  overlay_style::QUOTE_ATTRIBUTION_GAP_SCALE;
		const WrappedBlock quote = buildWrappedBlock(
			content.primary, layout.text_safe,
			canvas_height * overlay_style::QUOTE_TEXT_FONT_SCALE,
			canvas_height *
				overlay_style::QUOTE_TEXT_MIN_FONT_SCALE,
			overlay_style::QUOTE_FONT_WIDTH_ESTIMATE,
			overlay_style::LOWER_THIRD_LINE_SPACING, true, false,
			layout.text_safe.height - gap - attribution.height());
		const float group_height =
			quote.height() + gap + attribution.height();
		float y = layout.text_safe.y +
			  (layout.text_safe.height - group_height) * 0.5f;
		if (!quote.lines.empty()) {
			items.push_back(makeBlockItem(
				quote, OverlayTextRole::Primary,
				OverlayTextAlignment::Left,
				OverlayFontWeight::Regular, layout.text_safe.x, y,
				layout.text_safe.width));
			y += quote.height() + gap;
		}
		if (!attribution.lines.empty())
			items.push_back(makeBlockItem(
				attribution, OverlayTextRole::Secondary,
				OverlayTextAlignment::Left,
				OverlayFontWeight::Semibold, layout.text_safe.x,
				y, layout.text_safe.width));
	}

	return items;
}
