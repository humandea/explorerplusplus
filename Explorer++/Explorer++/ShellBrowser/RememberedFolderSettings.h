// Copyright (C) Explorer++ Project
// SPDX-License-Identifier: GPL-3.0-only
// See LICENSE in the top level directory

#pragma once

#include "SortModes.h"
#include "ViewModes.h"
#include "../Helper/SortDirection.h"

// The folder settings that are remembered for each folder (see
// RememberedFolderSettingsStore). This covers the view and sort settings; it deliberately doesn't
// cover settings like the filter or the hidden files toggle.
struct RememberedFolderSettings
{
	ViewMode viewMode = ViewMode::Icons;
	SortMode sortMode = SortMode::Name;
	SortDirection sortDirection = SortDirection::Ascending;
	SortMode groupMode = SortMode::Name;
	SortDirection groupSortDirection = SortDirection::Ascending;
	bool showInGroups = false;
	bool autoArrangeEnabled = true;

	// This is only used in tests.
	bool operator==(const RememberedFolderSettings &) const = default;
};
