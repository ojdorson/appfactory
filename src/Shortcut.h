#ifndef SHORTCUT_H
#define SHORTCUT_H


#include <String.h>
#include <Window.h>


class BStringView;


// Records the keys for the launcher. They are kept as an ordinary entry in Haiku's
// Shortcuts settings, so the Shortcuts preferences show and can change them too.
// what the launcher key is set to, for showing
BString		LauncherKeys();


class ShortcutWindow : public BWindow {
public:
								ShortcutWindow();

	virtual	void				DispatchMessage(BMessage* message, BHandler* handler);
	virtual	void				MessageReceived(BMessage* message);

private:
			void				_Show(const char* problem = NULL);

			BStringView*		fCurrent;
};


void	UseRingEntry();


#endif	// SHORTCUT_H
