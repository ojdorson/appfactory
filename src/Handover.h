#ifndef HANDOVER_H
#define HANDOVER_H


#include <File.h>
#include <FindDirectory.h>
#include <Path.h>
#include <Roster.h>

#include <string.h>


// When RadLauncher is installed, the launcher keys open its ring instead of this one.
static const char* kRadLauncher = "application/x-vnd.OJDorson-RadLauncher";


inline bool
RadLauncherInstalled()
{
	entry_ref ref;
	return be_roster->FindApp(kRadLauncher, &ref) == B_OK;
}


inline BPath
HandoverPath()
{
	BPath path;
	find_directory(B_USER_SETTINGS_DIRECTORY, &path, true);
	path.Append("AppFactory/launcher-handover");
	return path;
}


// on unless the user turned it off
inline bool
HandoverEnabled()
{
	BFile file(HandoverPath().Path(), B_READ_ONLY);
	char text[8] = "";
	ssize_t size = file.Read(text, sizeof(text) - 1);
	text[size > 0 ? size : 0] = '\0';
	return strcmp(text, "off") != 0;
}


inline void
SetHandoverEnabled(bool enabled)
{
	BFile file(HandoverPath().Path(), B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
	const char* text = enabled ? "on" : "off";
	file.Write(text, strlen(text));
}


#endif	// HANDOVER_H
