#ifndef SHORTCUT_H
#define SHORTCUT_H


#include <Window.h>


class BCheckBox;
class BRadioButton;
class BStringView;


// Records the keys for the launcher. They are kept as an ordinary entry in Haiku's
// Shortcuts settings, so the Shortcuts preferences show and can change them too.
class ShortcutWindow : public BWindow {
public:
								ShortcutWindow();

	virtual	void				DispatchMessage(BMessage* message, BHandler* handler);
	virtual	void				MessageReceived(BMessage* message);

private:
			void				_Show(const char* problem = NULL);

			BStringView*		fCurrent;
			BRadioButton*		fList;
			BRadioButton*		fRing;
			BCheckBox*			fHandover;
};


#endif	// SHORTCUT_H
