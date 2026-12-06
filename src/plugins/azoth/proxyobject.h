/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <QObject>
#include <QHash>
#include <QIcon>
#include <QColor>
#include <QDateTime>
#include <QRegularExpression>
#include "interfaces/azoth/iproxyobject.h"

namespace LC
{
namespace Azoth
{
	class EntriesManager;

	class FormatterProxyObject : public IFormatterProxyObject
	{
		QRegularExpression LinkRegexp_;
	public:
		FormatterProxyObject ();

		QList<QColor> GenerateColors (const QString&, QColor) const override;
		QString GetNickColor (const QString&, const QList<QColor>&) const override;
		QString FormatNickname (QString, QObject*, const QString&) const override;
		QString EscapeBody (QString, IMessage::EscapePolicy) const override;
		QString FormatBody (QString, QObject*, const QList<QColor>&) const override;
		void FormatLinks (QString&) override;
		QStringList FindLinks (const QString&) override;
	};

	class ProxyObject : public QObject
					  , public IProxyObject
	{
		Q_OBJECT
		Q_INTERFACES (LC::Azoth::IProxyObject)

		const QHash<QByteArray, AuthStatus> SerializedStr2AuthStatus_;

		FormatterProxyObject Formatter_;
		IAvatarsManager * const AvatarsManager_;
		EntriesManager& Entries_;
	public:
		ProxyObject (IAvatarsManager*, EntriesManager&, QObject* = nullptr);
	public slots:
		QObject* GetSettingsManager () override;
		void SetPassword (const QString&, QObject*) override;
		QString GetAccountPassword (QObject*, bool) override;
		bool IsAutojoinAllowed () override;
		QByteArray AuthStatusToString (AuthStatus) const override;
		AuthStatus AuthStatusFromString (const QByteArray&) const override;
		QObject* GetAccount (const QString&) const override;
		QList<QObject*> GetAllAccounts () const override;
		ICLEntry* GetEntry (const GlobalStrongestId&) const override;
		void OpenChat (const GlobalStrongestId&, const QString&, const QString&) const override;
		QWidget* FindOpenedChat (const GlobalStrongestId&) const override;
		Util::ResourceLoader* GetResourceLoader (PublicResourceLoader) const override;
		QIcon GetIconForState (State) const override;

		void InjectMessage (ICLEntry&, const InjectedMessage&) override;

		QString ToPlainBody (QString) override;

		bool IsMessageRead (QObject*) override;
		void MarkMessagesAsRead (QObject*) override;

		std::optional<CustomStatus> FindCustomStatus (const QString&) const override;
		QStringList GetCustomStatusNames () const override;

		QImage GetDefaultAvatar (int) const override;

		void RedrawItem (ICLEntry*) const override;

		const QObject* GetFirstUnreadMessage (QObject *entryObj) const override;

		IFormatterProxyObject& GetFormatterProxy () override;
		IAvatarsManager* GetAvatarsManager () override;
		IEntriesManager& GetEntriesManager () override;

		Hooks& GetHooks () override;
	};
}
}
