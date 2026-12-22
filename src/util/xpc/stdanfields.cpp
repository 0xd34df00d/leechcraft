/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "stdanfields.h"
#include <QMap>
#include <QList>
#include <interfaces/an/ianemitter.h>
#include <util/xpc/an/constants.h>

namespace LC::Util
{
	QList<AN::FieldData> GetStdANFields (const QString& type)
	{
		static const QMap<QString, QList<AN::FieldData>> values
		{
			{
				AN::CatIM,
				{
					{
						AN::Field::IMChatIsAttended,
						QObject::tr ("Chat is attended"),
						QObject::tr ("Whether the corresponding chat is the one you are interacting with right now."),
						QMetaType::Bool,
						{},
					},
					{
						AN::Field::IMChatIsCurrent,
						QObject::tr ("Chat is current"),
						QObject::tr ("Whether the corresponding chat is the selected tab in its window, even if that window is in the background."),
						QMetaType::Bool,
						{},
					},
					{
						AN::Field::IMChatIsOpen,
						QObject::tr ("Chat is open"),
						QObject::tr ("Whether the corresponding chat is currently open, perhaps in the background."),
						QMetaType::Bool,
						{},
					},
					{
						AN::Field::IMChatHasBeenOpened,
						QObject::tr ("Chat has been opened"),
						QObject::tr ("Whether the corresponding chat has ever been opened since LeechCraft started."),
						QMetaType::Bool,
						{},
					},
				}
			},
			{
				AN::TypeIMEventTuneChange,
				{
					{
						AN::Field::MediaTitle,
						QObject::tr ("Track title"),
						QObject::tr ("The track that the contact is currently listening to."),
						QMetaType::QString,
						{
							AN::TypeIMEventTuneChange
						}
					},
					{
						AN::Field::MediaAlbum,
						QObject::tr ("Track album"),
						QObject::tr ("The album that the contact is currently listening to."),
						QMetaType::QString,
						{
							AN::TypeIMEventTuneChange
						}
					},
					{
						AN::Field::MediaArtist,
						QObject::tr ("Track artist"),
						QObject::tr ("The artist the contact is currently listening to."),
						QMetaType::QString,
						{
							AN::TypeIMEventTuneChange
						}
					},
					{
						AN::Field::MediaLength,
						QObject::tr ("Track length"),
						QObject::tr ("Length of the track the contact is currently listening to."),
						QMetaType::Int,
						{
							AN::TypeIMEventTuneChange
						}
					}
				}
			},
			{
				AN::TypeIMEventActivityChange,
				{
					{
						AN::Field::IMActivityGeneral,
						QObject::tr ("General activity"),
						QObject::tr ("General activity of the contact."),
						QMetaType::QString,
						{
							AN::TypeIMEventActivityChange
						}
					},
					{
						AN::Field::IMActivitySpecific,
						QObject::tr ("Specific activity"),
						QObject::tr ("Specific activity of the contact within the given general activity."),
						QMetaType::QString,
						{
							AN::TypeIMEventActivityChange
						}
					},
					{
						AN::Field::IMActivityText,
						QObject::tr ("Activity text"),
						QObject::tr ("The comment set by the contact."),
						QMetaType::QString,
						{
							AN::TypeIMEventActivityChange
						}
					}
				}
			},
			{
				AN::TypeIMEventMoodChange,
				{
					{
						AN::Field::IMMoodGeneral,
						QObject::tr ("Mood"),
						QObject::tr ("The mood of the contact."),
						QMetaType::QString,
						{
							AN::TypeIMEventMoodChange
						}
					},
					{
						AN::Field::IMMoodText,
						QObject::tr ("Mood explanation text"),
						QObject::tr ("The text accompanying the mood set by the contact."),
						QMetaType::QString,
						{
							AN::TypeIMEventMoodChange
						}
					}
				}
			},
			{
				AN::TypeIMEventLocationChange,
				{
					{
						AN::Field::IMLocationLatitude,
						QObject::tr ("Latitude"),
						QObject::tr ("The latitude of the contact's current position."),
						QMetaType::Double,
						{
							AN::TypeIMEventLocationChange
						}
					},
					{
						AN::Field::IMLocationLongitude,
						QObject::tr ("Longitude"),
						QObject::tr ("The longitude of the contact's current position."),
						QMetaType::Double,
						{
							AN::TypeIMEventLocationChange
						}
					},
					{
						AN::Field::IMLocationCountry,
						QObject::tr ("Country"),
						QObject::tr ("The country the contact is currently in."),
						QMetaType::QString,
						{
							AN::TypeIMEventLocationChange
						}
					},
					{
						AN::Field::IMLocationLocality,
						QObject::tr ("Locality"),
						QObject::tr ("The the exact locality (like a city or a town) the contact is currently in."),
						QMetaType::QString,
						{
							AN::TypeIMEventLocationChange
						}
					}
				}
			},
			{
				AN::CatMediaPlayer,
				{
					{
						AN::Field::MediaPlayerURL,
						QObject::tr ("File URL"),
						QObject::tr ("URL to the file being played."),
						QMetaType::QUrl,
						{
							AN::TypeMediaPlaybackStatus
						}
					},
					{
						AN::Field::MediaPlaybackStatus,
						QObject::tr ("Playback status"),
						QObject::tr ("The status of the currently playing media file."),
						QMetaType::QString,
						{
							AN::TypeMediaPlaybackStatus
						},
						{
							{ "Stopped", QObject::tr ("Stopped") },
							{ "Paused", QObject::tr ("Paused") },
							{ "Playing", QObject::tr ("Playing") },
						}
					},
					{
						AN::Field::MediaTitle,
						QObject::tr ("Title metadata"),
						QObject::tr ("Title of the track being played."),
						QMetaType::QString,
						{
							AN::TypeMediaPlaybackStatus
						}
					},
					{
						AN::Field::MediaAlbum,
						QObject::tr ("Album metadata"),
						QObject::tr ("Album of the track being played."),
						QMetaType::QString,
						{
							AN::TypeMediaPlaybackStatus
						}
					},
					{
						AN::Field::MediaArtist,
						QObject::tr ("Artist metadata"),
						QObject::tr ("Artist of the track being played."),
						QMetaType::QString,
						{
							AN::TypeMediaPlaybackStatus
						}
					},
					{
						AN::Field::MediaLength,
						QObject::tr ("Length metadata"),
						QObject::tr ("Length of the track being played."),
						QMetaType::Int,
						{
							AN::TypeMediaPlaybackStatus
						}
					}
				}
			},
			{
				AN::CatNews,
				{
					{
						AN::Field::NewsSourceName,
						QObject::tr ("News source name"),
						QObject::tr ("The name of the news source that caused the notification."),
						QMetaType::QString,
						{
							AN::TypeNewsSourceBroken,
							AN::TypeNewsSourceUpdated
						}
					},
					{
						AN::Field::NewsSourceURL,
						QObject::tr ("News source URL"),
						QObject::tr ("The URL of the news source that caused the notification."),
						QMetaType::QString,
						{
							AN::TypeNewsSourceBroken,
							AN::TypeNewsSourceUpdated
						}
					}
				}
			},
			{
				AN::CatTerminal,
				{
					{
						AN::Field::TerminalActive,
						QObject::tr ("Terminal is active"),
						QObject::tr ("The terminal tab that caused the notification is active."),
						QMetaType::Bool,
						{
							AN::TypeTerminalBell,
							AN::TypeTerminalActivity,
							AN::TypeTerminalInactivity
						}
					}
				}
			}
		};

		if (!type.isEmpty ())
			return values.value (type);

		QList<AN::FieldData> result;
		for (const auto& list : values)
			result << list;
		return result;
	}
}
