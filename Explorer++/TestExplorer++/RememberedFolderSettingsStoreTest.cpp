// Copyright (C) Explorer++ Project
// SPDX-License-Identifier: GPL-3.0-only
// See LICENSE in the top level directory

#include "pch.h"
#include "ShellBrowser/RememberedFolderSettingsStore.h"
#include <gtest/gtest.h>

namespace
{

RememberedFolderSettings CreateSettings(ViewMode viewMode)
{
	RememberedFolderSettings settings;
	settings.viewMode = viewMode;
	settings.sortMode = SortMode::Size;
	settings.sortDirection = SortDirection::Descending;
	settings.groupMode = SortMode::Type;
	settings.groupSortDirection = SortDirection::Descending;
	settings.showInGroups = true;
	settings.autoArrangeEnabled = false;
	return settings;
}

}

TEST(RememberedFolderSettingsStoreTest, SettingsAreRememberedPerFolder)
{
	RememberedFolderSettingsStore store;
	store.RememberSettingsForFolder(L"c:\\folder-1", CreateSettings(ViewMode::Details));

	auto settings = store.GetSettingsForFolder(L"c:\\folder-1");
	ASSERT_TRUE(settings);
	EXPECT_EQ(*settings, CreateSettings(ViewMode::Details));

	// No settings have been customized for this folder.
	EXPECT_FALSE(store.GetSettingsForFolder(L"c:\\folder-2"));
}

TEST(RememberedFolderSettingsStoreTest, PathsAreMatchedCaseInsensitively)
{
	RememberedFolderSettingsStore store;
	store.RememberSettingsForFolder(L"c:\\Folder\\SubFolder", CreateSettings(ViewMode::List));

	auto settings = store.GetSettingsForFolder(L"C:\\FOLDER\\SUBFOLDER");
	ASSERT_TRUE(settings);
	EXPECT_EQ(settings->viewMode, ViewMode::List);
}

TEST(RememberedFolderSettingsStoreTest, RememberedSettingsReplaceExistingSettings)
{
	RememberedFolderSettingsStore store;
	store.RememberSettingsForFolder(L"c:\\folder-1", CreateSettings(ViewMode::Details));
	store.RememberSettingsForFolder(L"c:\\folder-1", CreateSettings(ViewMode::ExtraLargeIcons));

	auto settings = store.GetSettingsForFolder(L"c:\\folder-1");
	ASSERT_TRUE(settings);
	EXPECT_EQ(settings->viewMode, ViewMode::ExtraLargeIcons);
}

TEST(RememberedFolderSettingsStoreTest, OldestEntryEvictedWhenStoreIsFull)
{
	RememberedFolderSettingsStore store(2);
	store.RememberSettingsForFolder(L"c:\\folder-1", CreateSettings(ViewMode::Details));
	store.RememberSettingsForFolder(L"c:\\folder-2", CreateSettings(ViewMode::List));

	// Remembering settings for a folder that's already in the store shouldn't evict anything.
	store.RememberSettingsForFolder(L"c:\\folder-1", CreateSettings(ViewMode::Icons));
	EXPECT_TRUE(store.GetSettingsForFolder(L"c:\\folder-1"));
	EXPECT_TRUE(store.GetSettingsForFolder(L"c:\\folder-2"));

	store.RememberSettingsForFolder(L"c:\\folder-3", CreateSettings(ViewMode::Tiles));

	EXPECT_FALSE(store.GetSettingsForFolder(L"c:\\folder-1"));
	EXPECT_TRUE(store.GetSettingsForFolder(L"c:\\folder-2"));
	EXPECT_TRUE(store.GetSettingsForFolder(L"c:\\folder-3"));
}

TEST(RememberedFolderSettingsStoreTest, ResolvedSettingsPreferRememberedSettings)
{
	RememberedFolderSettingsStore store;
	store.RememberSettingsForFolder(L"c:\\folder-1", CreateSettings(ViewMode::Details));

	auto settings =
		store.ResolveSettingsForFolder(L"c:\\folder-1", false, CreateSettings(ViewMode::Icons));
	ASSERT_TRUE(settings);
	EXPECT_EQ(*settings, CreateSettings(ViewMode::Details));
}

TEST(RememberedFolderSettingsStoreTest, UnrememberedFolderResolvesToDefaults)
{
	RememberedFolderSettingsStore store;

	auto settings =
		store.ResolveSettingsForFolder(L"c:\\folder-1", false, CreateSettings(ViewMode::Icons));
	ASSERT_TRUE(settings);
	EXPECT_EQ(*settings, CreateSettings(ViewMode::Icons));
}

TEST(RememberedFolderSettingsStoreTest, InitialFolderKeepsTabSettings)
{
	RememberedFolderSettingsStore store;

	// When a tab is entering its initial folder and that folder hasn't been customized, the tab
	// should keep the settings it was created with (i.e. no settings are resolved).
	EXPECT_FALSE(
		store.ResolveSettingsForFolder(L"c:\\folder-1", true, CreateSettings(ViewMode::Icons)));

	// A customized folder should still have its settings restored on the initial navigation of a
	// tab.
	store.RememberSettingsForFolder(L"c:\\folder-1", CreateSettings(ViewMode::Details));

	auto settings =
		store.ResolveSettingsForFolder(L"c:\\folder-1", true, CreateSettings(ViewMode::Icons));
	ASSERT_TRUE(settings);
	EXPECT_EQ(*settings, CreateSettings(ViewMode::Details));
}
