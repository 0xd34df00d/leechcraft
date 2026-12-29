/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "fswinwatcher.h"
#include <vector>
#include <unistd.h>
#include <CoreGraphics/CoreGraphics.h>
#import <AppKit/NSRunningApplication.h>
#import <AppKit/NSWorkspace.h>

namespace LC::Kinotify
{
	namespace
	{
		template<typename T>
		bool GetNumber (CFDictionaryRef dict, CFStringRef key, T *out)
		{
			static_assert (sizeof (T) == sizeof (int));
			const auto num = static_cast<CFNumberRef> (CFDictionaryGetValue (dict, key));
			return num && CFNumberGetValue (num, kCFNumberIntType, out);
		}

		bool CoversSomeDisplay (CGRect rect)
		{
			uint32_t count = 0;
			if (CGGetActiveDisplayList (0, nullptr, &count) != kCGErrorSuccess || !count)
				return false;

			std::vector<CGDirectDisplayID> displays (count);
			if (CGGetActiveDisplayList (count, displays.data (), &count) != kCGErrorSuccess)
				return false;

			for (uint32_t i = 0; i < count; ++i)
				if (CGRectContainsRect (rect, CGDisplayBounds (displays [i])))
					return true;
			return false;
		}
	}

	bool IsCurrentWindowFullScreen ()
	{
		const auto frontApp = [[NSWorkspace sharedWorkspace] frontmostApplication];
		if (!frontApp || [frontApp processIdentifier] == getpid ())
			return false;
		const auto frontPid = [frontApp processIdentifier];

		// owner PID, layer and bounds are available without the Screen Recording permission
		const auto windows = CGWindowListCopyWindowInfo (kCGWindowListOptionOnScreenOnly | kCGWindowListExcludeDesktopElements,
				kCGNullWindowID);
		if (!windows)
			return false;

		// the list is ordered front to back, so the first normal-level window of the front app is its focused one
		bool result = false;
		for (CFIndex i = 0, size = CFArrayGetCount (windows); i < size; ++i)
		{
			const auto info = static_cast<CFDictionaryRef> (CFArrayGetValueAtIndex (windows, i));

			pid_t pid = 0;
			int layer = 0;
			if (!GetNumber (info, kCGWindowOwnerPID, &pid) || pid != frontPid ||
					!GetNumber (info, kCGWindowLayer, &layer) || layer != 0)
				continue;

			const auto boundsDict = static_cast<CFDictionaryRef> (CFDictionaryGetValue (info, kCGWindowBounds));
			CGRect bounds {};
			result = boundsDict &&
					CGRectMakeWithDictionaryRepresentation (boundsDict, &bounds) &&
					CoversSomeDisplay (bounds);
			break;
		}

		CFRelease (windows);
		return result;
	}
}
