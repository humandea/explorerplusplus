// Copyright (C) Explorer++ Project
// SPDX-License-Identifier: GPL-3.0-only
// See LICENSE in the top level directory

#pragma once

#include <set>
#include <string>

// Provides case-insensitive ordering of paths, for use with associative containers.
struct RecentItemPathLess
{
	bool operator()(const std::wstring &first, const std::wstring &second) const
	{
		return _wcsicmp(first.c_str(), second.c_str()) < 0;
	}
};

// The set of paths (matched case-insensitively) that are treated as special folders.
using SpecialFolderPathSet = std::set<std::wstring, RecentItemPathLess>;

// Returns the parsing paths of the known folders that should be treated as special folders in
// the recent items pane (i.e. that are displayed at the top level of the tree). These are
// filesystem folders (e.g. the Desktop) that don't have a GUID-style parsing path, but that
// should still be treated like the virtual special folders.
SpecialFolderPathSet GetSpecialFolderPaths();
