#ifndef UPDATER_H
#define UPDATER_H


#include <SupportDefs.h>

#include <Box.h>


// The update check every app has: App > Check for updates, a quiet check every so often that
// shows one notification when a newer version is out, and an "Updates" section for the
// preferences. The app never downloads or installs anything. Its settings are kept in the
// app's own settings folder, in the file "updates".
//
//	Updater::Start("RadLauncher", "ojdorson/radlauncher", "1.0-1");	// once, when the app starts
//	Updater::CheckNow();											// the menu item
//	Updater::PreferencesBox();										// in the preferences window
namespace Updater {

void	Start(const char* appName, const char* repository, const char* version);
void	CheckNow();

// how often the quiet check runs, in days; 0 is never
int32	Days();
void	SetDays(int32 days);

BBox*	PreferencesBox();

}	// namespace Updater


#endif	// UPDATER_H
