// Copyright (C) Explorer++ Project
// SPDX-License-Identifier: GPL-3.0-only
// See LICENSE in the top level directory

#include "stdafx.h"
#include "RememberedFolderSettingsStore.h"

RememberedFolderSettingsStore::RememberedFolderSettingsStore(std::size_t maxNumFolders) :
	m_maxNumFolders(maxNumFolders)
{
}

std::optional<RememberedFolderSettings> RememberedFolderSettingsStore::GetSettingsForFolder(
	const std::wstring &parsingPath) const
{
	auto itr = m_settings.find(parsingPath);

	if (itr == m_settings.end())
	{
		return std::nullopt;
	}

	return itr->second;
}

std::optional<RememberedFolderSettings> RememberedFolderSettingsStore::ResolveSettingsForFolder(
	const std::wstring &parsingPath, bool enteringInitialFolder,
	const RememberedFolderSettings &defaultSettings) const
{
	auto settings = GetSettingsForFolder(parsingPath);

	if (settings)
	{
		return settings;
	}

	if (enteringInitialFolder)
	{
		return std::nullopt;
	}

	return defaultSettings;
}

void RememberedFolderSettingsStore::RememberSettingsForFolder(const std::wstring &parsingPath,
	const RememberedFolderSettings &settings)
{
	if (m_settings.size() >= m_maxNumFolders && !m_settings.contains(parsingPath))
	{
		// The store is full, so an existing entry is evicted (the first entry in the container,
		// which is arbitrary) to make room for the new one.
		m_settings.erase(m_settings.begin());
	}

	m_settings.insert_or_assign(parsingPath, settings);
}
