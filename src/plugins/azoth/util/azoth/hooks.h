/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <concepts>
#include <QObject>
#include "azothutilconfig.h"

namespace LC::Azoth
{
	class ICLEntry;
	class IMessage;

	struct OutgoingMessage;

	class AZOTH_UTIL_API Hooks : public QObject
	{
		Q_OBJECT
	public:
		struct CancelTag {};
		struct AssertTag {};

		template<typename Tag>
		class Flag
		{
			bool IsSet_ = false;

			friend class HooksInstance;

			Flag () = default;
			Flag (const Flag&) = default;
			Flag& operator= (const Flag&) = default;
		public:
			bool IsCancelled () const requires std::same_as<Tag, CancelTag> { return IsSet_; }
			bool IsAsserted () const requires std::same_as<Tag, AssertTag> { return IsSet_; }
			void operator() () { IsSet_ = true; }
		};

		using CancellationFlag = Flag<CancelTag>;
		using AssertionFlag = Flag<AssertTag>;

		template<typename R>
		class ResultList
		{
			QList<R> Results_;

			friend class HooksInstance;

			ResultList () = default;
			ResultList (const ResultList&) = default;
			ResultList& operator= (const ResultList&) = default;
		public:
			template<typename... Args>
			void Append (Args&&... args) { Results_.emplace_back (std::forward<Args> (args)...); }
		};
	protected:
		using QObject::QObject;
	signals:
		void messageWillBeCreated (ICLEntry& entry,
				OutgoingMessage& message,
				CancellationFlag& cancel);

		void gotMessage (IMessage& msg, CancellationFlag& cancel);
		void gotMessage2 (IMessage& msg);

		/** @brief Whether the message is considered as unread.
		 *
		 * If it is marked as read, it will not be notified about, and the contact
		 * sending this message will not be marked as having (one more) unread message.
		 *
		 * @param message The message to check.
		 * @param markAsRead Flag the message as already read.
		 */
		void consideringAsUnread (const IMessage& message, CancellationFlag& markAsRead);

		/** @brief Whether the message is considered as a room highlight (aka mention).
		 *
		 * @param message The message to check.
		 * @param highlight Flag the message as a room highlight.
		 */
		void checkingHighlight (const IMessage& message, AssertionFlag& highlight);
	};
}
