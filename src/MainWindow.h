#ifndef MAIN_WINDOW_H
#define MAIN_WINDOW_H

#include <Messenger.h>
#include <String.h>
#include <Window.h>

#include "Site.h"

class BButton;
class BCheckBox;
class BFilePanel;
class BListView;
class BMenuItem;
class BMenuField;
class BTextControl;
class IconView;


class MainWindow : public BWindow {
public:
							MainWindow();
	virtual					~MainWindow();

	virtual	void			MessageReceived(BMessage* message);
	virtual	bool			QuitRequested();

private:
			Site*			_Selected();
			void			_Reload(const char* select);
			void			_ShowSelected();
			void			_Apply();
			void			_Fetch(const Site& site, bool icon);
			void			_Name(Site& site, BString name);
			void			_IconChanged(Site& site);

			std::vector<Site> fSites;
			BListView*		fList;
			IconView*		fIcon;
			BButton*		fChoose;
			BButton*		fFetch;
			BButton*		fOpen;
			BTextControl*	fName;
			BTextControl*	fURL;
			BButton*		fKeep;
			BMenuField*		fLinks;
			BMenuField*		fTabs;
			BCheckBox*		fToolbar;
			BCheckBox*		fDeskbar;
			BButton*		fLogin;
			BButton*		fAddons;
			BButton*		fRemove;
			BMenuItem*		fOpenItem;
			BMenuItem*		fChooseItem;
			BMenuItem*		fFetchItem;
			BMenuItem*		fRemoveItem;
			BMessenger		fPreferences;
			BFilePanel*		fPanel;
};


#endif	// MAIN_WINDOW_H
