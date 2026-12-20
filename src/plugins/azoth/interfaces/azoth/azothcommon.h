/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <variant>
#include <QHashFunctions>
#include <QMetaType>
#include <util/sll/richtextstring.h>
#include <interfaces/azoth/imessage.h>

namespace LC::Azoth
{
	class AccountId
	{
		QString Id_;

		AccountId () = delete;
		explicit AccountId (const QString& id) : Id_ { id } {}
	public:
		static AccountId FromString (const QString& str) { return AccountId { str }; }
		static AccountId FromUtf8 (const QByteArray& utf8) { return AccountId { QString::fromUtf8 (utf8) }; }

		[[nodiscard]] QString ToString () const { return Id_; }
		[[nodiscard]] QByteArray ToUtf8 () const { return Id_.toUtf8 (); }

		auto operator<=> (const AccountId&) const = default;

		friend size_t qHash (const AccountId& id, size_t seed = 0) { return qHash (id.Id_, seed); }
	};

	enum class IdKind : std::uint8_t
	{
		Persistent,
		Conventional,
	};

	template<IdKind>
	class EntryId
	{
		QString Id_;

		EntryId () = delete;
		explicit EntryId (const QString& id) : Id_ { id } {}
	public:
		static EntryId FromString (const QString& id) { return EntryId { id }; }

		auto operator<=> (const EntryId&) const = default;

		friend size_t qHash (const EntryId& id, size_t seed = 0) { return qHash (id.Id_, seed); }

		[[nodiscard]] QString ToString () const { return Id_; }
	};

	using EntryPersistentId = EntryId<IdKind::Persistent>;
	using EntryConventionalId = EntryId<IdKind::Conventional>;

	template<IdKind K>
	struct GlobalId
	{
		AccountId AccountId_;
		EntryId<K> EntryId_;

		auto operator<=> (const GlobalId&) const = default;

		friend size_t qHash (const GlobalId& id, size_t seed = 0) { return qHashMulti (seed, id.AccountId_, id.EntryId_); }

		[[nodiscard]] QString ToString () const { return AccountId_.ToString () + ':' + EntryId_.ToString (); }
	};

	using GlobalPersistentId = GlobalId<IdKind::Persistent>;
	using GlobalConventionalId = GlobalId<IdKind::Conventional>;

	template<template<IdKind> typename Id>
	struct StrongestId : std::variant<Id<IdKind::Persistent>, Id<IdKind::Conventional>>
	{
		using Base = std::variant<Id<IdKind::Persistent>, Id<IdKind::Conventional>>;
		using Base::Base;

		auto operator<=> (const StrongestId&) const = default;

		friend size_t qHash (const StrongestId& strongestId, size_t seed = 0)
		{
			const auto index = strongestId.index ();
			return std::visit ([&] (const auto& id) { return qHashMulti (seed, index, id); }, strongestId.ToVariant ());
		}

		[[nodiscard]] QString ToString () const
		{
			return std::visit ([] (const auto& id) { return id.ToString (); }, *this);
		}

		[[nodiscard]] const Base& ToVariant () const
		{
			return *this;
		}

		IdKind GetKind () const
		{
			return std::visit ([]<IdKind K> (const Id<K>&) { return K; }, *this);
		}
	};

	using EntryStrongestId = StrongestId<EntryId>;
	using GlobalStrongestId = StrongestId<GlobalId>;

	inline GlobalStrongestId AsGlobalId (AccountId accountId, const EntryStrongestId& entryId)
	{
		return std::visit ([&accountId] (const auto& id) { return GlobalStrongestId { GlobalId { std::move (accountId), id } }; },
				entryId);
	}

	inline AccountId GetAccountId (const GlobalStrongestId& strongestId)
	{
		return std::visit ([] (const auto& id) { return id.AccountId_; }, strongestId.ToVariant ());
	}

	/** @brief Describes possible presence states of an account or a
	 * contact.
	 */
	enum State : std::uint8_t
	{
		SOffline,
		SOnline,
		SAway,
		SXA,
		SDND,
		SChat,
		SInvisible,
		SProbe,
		SError,
		SInvalid,

		/** Makes sense only for account state. This state is used when
		 * account is connecting and the moment and hasn't connected
		 * successfully and neither has failed yet.
		 */
		SConnecting
	};

	/** @brief Compares two states according to the implied desire to
	 * have a conversation.
	 *
	 * State \em s1 is less than state \em s2 if a contact in state
	 * \em s1 is more likely to want or be ready to have a conversation
	 * than a contact in state \em s2.
	 *
	 * For instance, <code>IsLess(State::SOnline, State::SDND)</code>
	 * holds, just as <code>IsLess(State::SChat, State::SOnline)</code>
	 * does.
	 *
	 * @param[in] s1 First state to compare.
	 * @param[in] s2 Second state to compare.
	 * @return Whether \em s1 implies more desire to have a conversation
	 * than \em s2.
	 */
	constexpr bool IsLess (State s1, State s2)
	{
		constexpr int order [] = { 7, 3, 4, 5, 6, 1, 2, 8, 9, 10, 11 };
		return order [s1] < order [s2];
	}

	/** Represents possible state of authorizations between two
	 * entities: our user and a remote contact.
	 *
	 * Modelled after RFC 3921, Section 9.
	 */
	enum AuthStatus
	{
		/** Contact and user are not subscribed to each other, and
		 * neither has requested a subscription from the other.
		 */
		ASNone = 0x00,

		/** Contact is subscribed to user (one-way).
		 */
		ASFrom = 0x01,

		/** User is subscribed to contact (one-way).
		 */
		ASTo = 0x02,

		/** User and contact are subscribed to each other (two-way).
		 */
		ASBoth = 0x03,

		/** Contact has requested our subscription.
		 */
		ASContactRequested = 0x08
	};

	/** Represents possible chat states.
	 *
	 * Modelled after XMPP XEP-085.
	 */
	enum ChatPartState : std::uint8_t
	{
		/** Unknown chat state.
		 */
		CPSNone,

		/** User is actively participating in the chat session.
		 */
		CPSActive,

		/** User has not been actively participating in the chat
		 * session.
		 */
		CPSInactive,

		/** User has effectively ended their participation in the chat
		 * session.
		 */
		CPSGone,

		/** User is composing a message.
		 */
		CPSComposing,

		/** User had been composing but now has stopped.
		 */
		CPSPaused
	};

	inline bool IsEngagedState (ChatPartState state)
	{
		switch (state)
		{
		case CPSActive:
		case CPSPaused:
		case CPSComposing:
			return true;
		default:
			return false;
		}
	}

	/** @brief A custom saved named status.
	 */
	struct CustomStatus
	{
		/** @brief The name of this status.
		 */
		QString Name_;

		/** @brief The state associated with this status.
		 */
		State State_;

		/** @brief The status text associated with this status.
		 */
		QString Text_;
	};

	/** @brief Describes an entry's status.
	 *
	 * A status is a combination of an entry state (one of several states
	 * described by the State enumeration) and an associated status string
	 * defined by the contact.
	 *
	 * @sa State
	 */
	struct EntryStatus
	{
		/** @brief The general state of the entry.
		 */
		State State_ = SOffline;

		/** @brief The string of the entry accompanying its state.
		 */
		Util::PlainTextString StatusString_ {};

		bool operator== (const EntryStatus& es2) const = default;
	};
}

Q_DECLARE_METATYPE (LC::Azoth::ChatPartState)
Q_DECLARE_METATYPE (LC::Azoth::EntryStatus)
Q_DECLARE_METATYPE (LC::Azoth::State)
