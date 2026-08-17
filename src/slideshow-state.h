/*
obs-text-slideshow
Copyright (C) 2021 Joshua Wong jbwong05@gmail.com

This program is free software; you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 2 of the License, or
(at your option) any later version.
*/

#pragma once

#include <cstddef>

std::size_t slideshow_next_index(std::size_t current,
				 std::size_t count) noexcept;
std::size_t slideshow_previous_index(std::size_t current,
				     std::size_t count) noexcept;
bool slideshow_should_advance(bool pause_on_deactivate, bool manual,
			      bool stopped, bool paused) noexcept;
