/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "chattabwebview.h"
#include <QContextMenuEvent>
#include <QDropEvent>
#include <QWebEngineContextMenuRequest>
#include <QPointer>
#include <QMenu>
#include <QDesktopServices>
#include <QUrlQuery>
#include <interfaces/core/ientitymanager.h>
#include <util/gui/util.h>
#include <util/xpc/util.h>
#include <util/xpc/stddatafiltermenucreator.h>
#include <util/sll/util.h>
#include <util/sll/qtutil.h>
#include <interfaces/idatafilter.h>
#include <interfaces/core/icoreproxy.h>
#include "interfaces/azoth/iclentry.h"
#include "util/azoth/entryidops.h"
#include "../../actionsmanager.h"
#include "../../core.h"

namespace LC::Azoth
{
	class ChatTabWebPage final : public QWebEnginePage
	{
		ChatTabWebView * const View_;
	public:
		ChatTabWebPage (QWebEngineProfile *profile, ChatTabWebView *view)
		: QWebEnginePage { profile, view }
		, View_ { view }
		{
		}
	protected:
		bool acceptNavigationRequest (const QUrl& url, NavigationType type, bool) override
		{
			if (type != NavigationTypeLinkClicked)
				return true;

			emit View_->linkClicked (url, true);
			return false;
		}
	};

	void ChatTabWebView::InitializePage (QWebEngineProfile *profile, const EntriesManager& entries)
	{
		setPage (new ChatTabWebPage { profile, this });
		page ()->setBackgroundColor (palette ().color (QPalette::Window));

		Entries_ = &entries;
	}

	void ChatTabWebView::SetQuoteAction (QAction *act)
	{
		QuoteAct_ = act;
	}

	void ChatTabWebView::SetDropHandler (DndUtil::DropHandler handler)
	{
		DropHandler_ = std::move (handler);
	}

	void ChatTabWebView::contextMenuEvent (QContextMenuEvent *e)
	{
		QPointer<QMenu> menu (new QMenu (this));
		const auto menuGuard = Util::MakeScopeGuard ([&menu] { delete menu; });

		const auto& r = *lastContextMenuRequest ();

		if (!r.linkUrl ().isEmpty ())
		{
			if (r.linkUrl ().scheme () == "azoth"_ql)
				HandleNick (menu, r.linkUrl ());
			else
				HandleURL (menu, r.linkUrl ());
		}

		const auto& text = page ()->selectedText ();
		if (!text.isEmpty ())
		{
			menu->addAction (pageAction (QWebEnginePage::Copy));
			menu->addAction (QuoteAct_);

			if (!text.contains (' ') && text.contains ('.'))
				menu->addAction (tr ("Open as URL"),
						this,
						[text]
						{
							const auto& e = Util::MakeEntity (QUrl::fromUserInput (text.trimmed ()),
									{},
									OnlyHandle | FromUserInitiated);
							GetProxyHolder ()->GetEntityManager ()->HandleEntity (e);
						});

			menu->addSeparator ();

			menu->addAction (tr ("Highlight all occurrences"),
					this,
					[this, text] { emit chatWindowSearchRequested (text.trimmed ()); });

			menu->addSeparator ();

			new Util::StdDataFilterMenuCreator (text,
					Core::Instance ().GetProxy ()->GetEntityManager (), menu);
		}

		if (r.mediaType () == QWebEngineContextMenuRequest::MediaTypeImage)
			menu->addAction (pageAction (QWebEnginePage::CopyImageToClipboard));

		/* TODO
		if (settings ()->testAttribute (QWebSettings::DeveloperExtrasEnabled))
			menu->addAction (pageAction (QWebEnginePage::InspectElement));
		 */

		if (menu->isEmpty ())
			return;

		menu->exec (mapToGlobal (e->pos ()));
	}

	void ChatTabWebView::dragEnterEvent (QDragEnterEvent *e)
	{
		// the base class is kept out of the drags: the web view would handle drops by navigating to them
		if (DropHandler_.CanDrop_ (*e->mimeData ()))
			Util::AcceptEventAsCopy (*e);
	}

	void ChatTabWebView::dragMoveEvent (QDragMoveEvent *e)
	{
		Util::AcceptEventAsCopy (*e);
	}

	void ChatTabWebView::dragLeaveEvent (QDragLeaveEvent*)
	{
	}

	void ChatTabWebView::dropEvent (QDropEvent *e)
	{
		if (DropHandler_.Drop_ (*e->mimeData ()))
			Util::AcceptEventAsCopy (*e);
	}

	void ChatTabWebView::HandleNick (QMenu *menu, const QUrl& nickUrl)
	{
		const auto& entryIdValue = QUrlQuery { nickUrl }.queryItemValue ("entryId"_qs, QUrl::FullyDecoded);
		const auto& entryId = Deserialize<GlobalStrongestId> (entryIdValue);
		if (!entryId && !entryIdValue.isEmpty ())
			qWarning () << "invalid entry id" << entryIdValue;

		const auto entry = Entries_->GetEntryOrNull (entryId);
		if (!entry)
			return;

		QList<QAction*> actions;

		const auto manager = Core::Instance ().GetActionsManager ();
		for (const auto act : manager->GetEntryActions (entry))
			if (manager->GetAreasForAction (act).contains (ActionsManager::CLEAAChatCtxtMenu))
				actions << act;

		menu->addActions (actions);

		menu->addAction (tr ("Highlight the nickname"),
				this,
				[this, name = entry->GetEntryName ().GetPlainText ()] { emit chatWindowSearchRequested (name); });
	}

	void ChatTabWebView::HandleURL (QMenu *menu, const QUrl& url)
	{
		menu->addAction (tr ("Open"),
				this,
				[url]
				{
					const auto& e = Util::MakeEntity (url,
							{},
							OnlyHandle | FromUserInitiated);
					GetProxyHolder ()->GetEntityManager ()->HandleEntity (e);
				});
		menu->addAction (tr ("Save..."),
				this,
				[url]
				{
					auto e = Util::MakeEntity (url,
							{},
							FromUserInitiated);
					static const QStringList semantics { QStringLiteral ("fetch"), QStringLiteral ("save") };
					e.Additional_ [QStringLiteral ("AllowedSemantics")] = semantics;
					GetProxyHolder ()->GetEntityManager ()->HandleEntity (e);
				});
		menu->addAction (tr ("Open externally"),
				this,
				[url] { QDesktopServices::openUrl (url); });
		menu->addAction (pageAction (QWebEnginePage::CopyLinkToClipboard));
		menu->addSeparator ();
	}
}
