// Copyright (C) Explorer++ Project
// SPDX-License-Identifier: GPL-3.0-only
// See LICENSE in the top level directory

#include "stdafx.h"
#include "RecentItemsIconManager.h"
#include "IconFetcher.h"
#include "Runtime.h"
#include "RuntimeHelper.h"
#include "../Helper/ImageHelper.h"
#include "../Helper/ShellHelper.h"

RecentItemsIconManager::RecentItemsIconManager(const Runtime *runtime, IconFetcher *iconFetcher,
	int iconWidth, int iconHeight) :
	m_runtime(runtime),
	m_iconFetcher(iconFetcher)
{
	m_imageList.reset(ImageList_Create(iconWidth, iconHeight, ILC_COLOR32 | ILC_MASK, 0, 1));
	CHECK(m_imageList);

	SHGetImageList(SHIL_SYSSMALL, IID_PPV_ARGS(&m_systemImageList));

	m_defaultFolderIconSystemImageListIndex =
		m_iconFetcher->GetDefaultIconIndex(DefaultIconType::Folder);
	m_defaultFileIconSystemImageListIndex =
		m_iconFetcher->GetDefaultIconIndex(DefaultIconType::File);

	m_defaultFolderIconIndex = ImageHelper::CopyImageListIcon(m_imageList.get(),
		reinterpret_cast<HIMAGELIST>(m_systemImageList.get()),
		m_defaultFolderIconSystemImageListIndex);
	m_defaultFileIconIndex = ImageHelper::CopyImageListIcon(m_imageList.get(),
		reinterpret_cast<HIMAGELIST>(m_systemImageList.get()),
		m_defaultFileIconSystemImageListIndex);

	m_imageListHandle = m_imageList.get();
}

wil::unique_himagelist RecentItemsIconManager::TakeImageList()
{
	auto imageList = std::move(m_imageList);
	return imageList;
}

int RecentItemsIconManager::GetIconIndexForPath(const std::wstring &path, RecentItem::Kind kind,
	const IconAvailableCallback &callback)
{
	auto cachedIconIndex = m_iconFetcher->MaybeGetCachedIconIndex(path);

	if (cachedIconIndex)
	{
		return AddSystemIconToImageList(*cachedIconIndex, kind);
	}

	RetrieveIconForPath(m_weakPtrFactory.GetWeakPtr(), path, kind, callback);

	return GetDefaultIconIndex(kind);
}

concurrencpp::null_result RecentItemsIconManager::RetrieveIconForPath(
	WeakPtr<RecentItemsIconManager> weakSelf, const std::wstring &path, RecentItem::Kind kind,
	IconAvailableCallback callback)
{
	auto *runtime = weakSelf->m_runtime;
	auto iconFetcher = weakSelf->m_iconFetcher;

	auto iconInfo =
		co_await iconFetcher->GetIconIndexAsync(path, weakSelf->m_stopSource.get_token());

	co_await ResumeOnUiThread(runtime);

	if (!weakSelf || !callback)
	{
		co_return;
	}

	if (!iconInfo || iconInfo->iconIndex == weakSelf->GetDefaultSystemIconIndex(kind))
	{
		// Either the icon lookup failed, or the item is using the default icon for its type, in
		// which case nothing else needs to happen.
		co_return;
	}

	int copiedIconIndex = weakSelf->AddSystemIconToImageList(iconInfo->iconIndex, kind);
	callback(copiedIconIndex);
}

int RecentItemsIconManager::GetDefaultIconIndex(RecentItem::Kind kind) const
{
	return kind == RecentItem::Kind::Folder ? m_defaultFolderIconIndex : m_defaultFileIconIndex;
}

std::optional<int> RecentItemsIconManager::MaybeGetCachedIconIndex(const std::wstring &path,
	RecentItem::Kind kind) const
{
	auto cachedIconIndex = m_iconFetcher->MaybeGetCachedIconIndex(path);

	if (!cachedIconIndex)
	{
		return std::nullopt;
	}

	return AddSystemIconToImageList(*cachedIconIndex, kind);
}

int RecentItemsIconManager::GetDefaultSystemIconIndex(RecentItem::Kind kind) const
{
	return kind == RecentItem::Kind::Folder ? m_defaultFolderIconSystemImageListIndex
											: m_defaultFileIconSystemImageListIndex;
}

int RecentItemsIconManager::AddSystemIconToImageList(int systemIconIndex,
	RecentItem::Kind kind) const
{
	if (systemIconIndex == GetDefaultSystemIconIndex(kind))
	{
		return GetDefaultIconIndex(kind);
	}

	return ImageHelper::CopyImageListIcon(m_imageListHandle,
		reinterpret_cast<HIMAGELIST>(m_systemImageList.get()), systemIconIndex);
}
