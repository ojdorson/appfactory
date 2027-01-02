#ifndef PREFERENCES_H
#define PREFERENCES_H


#include <Messenger.h>
#include <Window.h>

class BCheckBox;
class BMenuField;
class BStringView;


// sent to the main window, which does the work
const uint32 kMsgGroup = 'grup';
const uint32 kMsgTray = 'tray';


class PreferencesWindow : public BWindow {
public:
								PreferencesWindow(const BMessenger& target);

	virtual	void				MessageReceived(BMessage* message);
	virtual	void				WindowActivated(bool active);

private:
			void				_Update();
			void				_SaveDefaults();

			BMessenger			fTarget;
			BCheckBox*			fTray;
			BCheckBox*			fGroup;
			BStringView*		fKey;
			BMenuField*			fLinks;
			BMenuField*			fTabs;
			BCheckBox*			fToolbar;
			BCheckBox*			fDeskbar;
};


#endif	// PREFERENCES_H
