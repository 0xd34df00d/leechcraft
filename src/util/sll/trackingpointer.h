/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <functional>
#include <stdexcept>
#include <QObject>
#include <QPointer>
#include "sllconfig.h"

namespace LC::Util
{
	struct UTIL_SLL_API BadTrackingPointerAccess : std::runtime_error
	{
		BadTrackingPointerAccess ();
	};

	[[noreturn, gnu::cold]]
	UTIL_SLL_API void ReportBadAccess ();

	namespace detail
	{
		template<typename T>
		struct GetQObjectOf
		{
			constexpr auto operator() (T *ptr) const
			{
				if constexpr (std::is_base_of_v<QObject, T>)
				{
					if constexpr (std::is_const_v<T>)
						return static_cast<const QObject*> (ptr);
					else
						return static_cast<QObject*> (ptr);
				}
				else
					return ptr->GetQObject ();
			}
		};
	}

	template<typename T, auto QObjectGetter = detail::GetQObjectOf<T> {}>
	class TrackingPointer
	{
		T *Ptr_ = nullptr;
		QPointer<const QObject> Guard_;
	public:
		TrackingPointer () = default;

		explicit (false) TrackingPointer (T *ptr)
		: Ptr_ { ptr }
		, Guard_ { ptr ? std::invoke (QObjectGetter, ptr) : nullptr }
		{
		}

		explicit (false) TrackingPointer (T& ref)
		: TrackingPointer { &ref }
		{
		}

		TrackingPointer (const TrackingPointer&) = default;
		TrackingPointer (TrackingPointer&&) = default;
		TrackingPointer& operator= (const TrackingPointer&) = default;
		TrackingPointer& operator= (TrackingPointer&&) = default;
		~TrackingPointer () = default;

		auto operator<=> (const TrackingPointer& other) const
		{
			return std::compare_three_way {} (Ptr_, other.Ptr_);
		}

		bool operator== (const TrackingPointer& other) const
		{
			return Ptr_ == other.Ptr_;
		}

		explicit operator bool () const
		{
			return Guard_;
		}

		T* UnsafeGet () const
		{
			return Ptr_;
		}

		T* GetOrNull () const
		{
			return Guard_ ? Ptr_ : nullptr;
		}

		T* operator-> () const
		{
			if (!Guard_)
				ReportBadAccess ();
			return Ptr_;
		}

		T& operator* () const
		{
			if (!Guard_)
				ReportBadAccess ();
			return *Ptr_;
		}

		void Reset ()
		{
			Guard_ = {};
			Ptr_ = nullptr;
		}

		friend size_t qHash (const TrackingPointer& ptr, size_t seed = 0)
		{
			return ::qHash (ptr.Ptr_, seed);
		}
	};
}
