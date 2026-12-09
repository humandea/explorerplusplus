// Copyright (C) Explorer++ Project
// SPDX-License-Identifier: GPL-3.0-only
// See LICENSE in the top level directory

#pragma once

#include "RememberedFolderSettings.h"
#include <cstddef>
#include <map>
#include <optional>
#include <string>

// Remembers the settings customized for each folder, so that they can be restored when the folder
// is navigated to again (in any tab). Settings are only remembered for folders that have actually
// been customized; other folders have no entry here. The store is in-memory only, so the
// remembered settings last for the current session.
class RememberedFolderSettingsStore
{
public:
	// Provides case-insensitive ordering of paths, for use with the associative container below.
	struct CaseInsensitiveLess
	{
		bool operator()(const std::wstring &first, const std::wstring &second) const
		{
			return _wcsicmp(first.c_str(), second.c_str()) < 0;
		}
	};

	static constexpr std::size_t DEFAULT_MAX_NUM_FOLDERS = 1000;

	explicit RememberedFolderSettingsStore(std::size_t maxNumFolders = DEFAULT_MAX_NUM_FOLDERS);

	// Returns the settings remembered for the given folder, or nullopt if no settings have been
	// customized for it. Paths are matched case-insensitively.
	std::optional<RememberedFolderSettings> GetSettingsForFolder(
		const std::wstring &parsingPath) const;

	// Returns the settings that should be applied when navigating to the given folder: the
	// settings remembered for that folder, the provided defaults (when the folder hasn't been
	// customized), or nullopt (when enteringInitialFolder is set, in which case the tab should
	// keep the settings it was created with).
	std::optional<RememberedFolderSettings> ResolveSettingsForFolder(
		const std::wstring &parsingPath, bool enteringInitialFolder,
		const RememberedFolderSettings &defaultSettings) const;

	// Remembers the settings for the given folder, replacing any settings previously remembered
	// for it.
	void RememberSettingsForFolder(const std::wstring &parsingPath,
		const RememberedFolderSettings &settings);

private:
	std::map<std::wstring, RememberedFolderSettings, CaseInsensitiveLess> m_settings;
	std::size_t m_maxNumFolders;
};
