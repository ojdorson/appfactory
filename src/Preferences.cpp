#include "Preferences.h"

#include <Box.h>
#include <Button.h>
#include <Catalog.h>
#include <CheckBox.h>
#include <LayoutBuilder.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <PopUpMenu.h>
#include <StringView.h>
#include <TextView.h>

#include "Shortcut.h"
#include "Site.h"
#include "Tray.h"
#include "Updater.h"

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "Preferences"


static const uint32 kChanged = 'chng';
static const uint32 kChangeKey = 'ckey';


static BTextView*
Note(const char* text)
{
	BTextView* note = new BTextView("note");
	note->SetText(text);
	note->MakeEditable(false);
	note->MakeSelectable(false);
	note->SetViewUIColor(B_PANEL_BACKGROUND_COLOR);
	note->SetLowUIColor(B_PANEL_BACKGROUND_COLOR);
	note->SetHighUIColor(B_PANEL_TEXT_COLOR);
	// a text view does not tell the layout how tall it gets when it wraps
	float width = be_plain_font->Size() * 34;
	note->SetWordWrap(true);
	note->ResizeTo(width, 1000);
	note->SetTextRect(BRect(0, 0, width, 1000));
	float height = note->TextHeight(0, note->CountLines());
	note->SetExplicitMinSize(BSize(width, height));
	note->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, height));
	return note;
}


static BBox*
Section(const char* label)
{
	BBox* box = new BBox("section");
	box->SetLabel(label);
	return box;
}


PreferencesWindow::PreferencesWindow(const BMessenger& target)
	:
	BWindow(BRect(0, 0, 100, 100), B_TRANSLATE("AppFactory preferences"),
		B_TITLED_WINDOW_LOOK, B_NORMAL_WINDOW_FEEL,
		B_AUTO_UPDATE_SIZE_LIMITS | B_NOT_ZOOMABLE | B_CLOSE_ON_ESCAPE),
	fTarget(target)
{
	float top = be_plain_font->Size() * 1.8f;

	fTray = new BCheckBox("tray", B_TRANSLATE("Show AppFactory in the Deskbar tray"),
		new BMessage(kMsgTray));
	fGroup = new BCheckBox("group", B_TRANSLATE("Group the apps in a Deskbar folder"),
		new BMessage(kMsgGroup));
	fKey = new BStringView("key", "");

	BBox* deskbar = Section(B_TRANSLATE("Deskbar"));
	BLayoutBuilder::Group<>(deskbar, B_VERTICAL, B_USE_HALF_ITEM_SPACING)
		.SetInsets(B_USE_DEFAULT_SPACING, top, B_USE_DEFAULT_SPACING, B_USE_DEFAULT_SPACING)
		.Add(fTray)
		.Add(Note(B_TRANSLATE("The tray menu lists your apps, and keeps the launcher key "
			"ready.")))
		.Add(fGroup)
		.Add(Note(B_TRANSLATE("Puts the apps in a folder called AppFactory in the Deskbar's "
			"Applications menu, instead of beside the other programs. RadLauncher's App "
			"Factory pool follows this choice.")));

	BBox* launcher = Section(B_TRANSLATE("Launcher shortcut"));
	BLayoutBuilder::Group<>(launcher, B_VERTICAL, B_USE_HALF_ITEM_SPACING)
		.SetInsets(B_USE_DEFAULT_SPACING, top, B_USE_DEFAULT_SPACING, B_USE_DEFAULT_SPACING)
		.AddGroup(B_HORIZONTAL)
			.Add(fKey)
			.AddGlue()
			.Add(new BButton(B_TRANSLATE("Change" B_UTF8_ELLIPSIS), new BMessage(kChangeKey)))
		.End()
		.Add(Note(B_TRANSLATE("The key that opens the ring of your apps around the pointer. "
			"RadLauncher can share this key.")));

	Site defaults = Site::Defaults();
	BPopUpMenu* links = new BPopUpMenu("links");
	const char* labels[] = { "Firefox", B_TRANSLATE("Preferred browser"),
		B_TRANSLATE("This app") };
	for (int32 i = 0; i < 3; i++)
		links->AddItem(new BMenuItem(labels[i], new BMessage(kChanged)));
	links->ItemAt(defaults.links)->SetMarked(true);
	BPopUpMenu* same = new BPopUpMenu("same");
	same->AddItem(new BMenuItem(B_TRANSLATE("New window"), new BMessage(kChanged)));
	same->AddItem(new BMenuItem(B_TRANSLATE("New tab"), new BMessage(kChanged)));
	same->ItemAt(defaults.tabs ? 1 : 0)->SetMarked(true);
	fLinks = new BMenuField(B_TRANSLATE("Links out of the app:"), links);
	fTabs = new BMenuField(B_TRANSLATE("Same-site links open in:"), same);
	fToolbar = new BCheckBox(B_TRANSLATE("Show toolbar"), new BMessage(kChanged));
	fDeskbar = new BCheckBox(B_TRANSLATE("Add to Deskbar's Applications menu"),
		new BMessage(kChanged));
	fToolbar->SetValue(defaults.toolbar);
	fDeskbar->SetValue(defaults.deskbar);

	BBox* fresh = Section(B_TRANSLATE("New apps"));
	BLayoutBuilder::Group<>(fresh, B_VERTICAL, B_USE_HALF_ITEM_SPACING)
		.SetInsets(B_USE_DEFAULT_SPACING, top, B_USE_DEFAULT_SPACING, B_USE_DEFAULT_SPACING)
		.AddGrid(B_USE_DEFAULT_SPACING, B_USE_HALF_ITEM_SPACING)
			.AddMenuField(fTabs, 0, 0)
			.AddMenuField(fLinks, 0, 1)
			.Add(fToolbar, 1, 2)
			.Add(fDeskbar, 1, 3)
		.End()
		.Add(Note(B_TRANSLATE("What a new app starts with. The apps already made keep their "
			"own settings.")));

	BLayoutBuilder::Group<>(this, B_VERTICAL, B_USE_DEFAULT_SPACING)
		.SetInsets(B_USE_WINDOW_INSETS)
		.Add(deskbar)
		.Add(launcher)
		.Add(fresh)
		.Add(Updater::PreferencesBox());
	_Update();
	CenterOnScreen();
}


void
PreferencesWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgTray:
		case kMsgGroup:
			fTarget.SendMessage(message->what);
			break;
		case B_SET_PROPERTY:
			Activate();
			break;
		case kChangeKey:
			(new ShortcutWindow())->Show();
			break;
		case kChanged:
			_SaveDefaults();
			break;
		default:
			BWindow::MessageReceived(message);
	}
}


// the keys can change in their own window, and the tray in its own menu
void
PreferencesWindow::WindowActivated(bool active)
{
	if (active)
		_Update();
}


void
PreferencesWindow::_Update()
{
	fTray->SetValue(TrayShown() ? B_CONTROL_ON : B_CONTROL_OFF);
	fGroup->SetValue(Site::Grouped() ? B_CONTROL_ON : B_CONTROL_OFF);
	BString key(B_TRANSLATE("Shortcut: %keys%"));
	key.ReplaceFirst("%keys%", LauncherKeys());
	fKey->SetText(key);
}


void
PreferencesWindow::_SaveDefaults()
{
	Site defaults;
	defaults.links = fLinks->Menu()->IndexOf(fLinks->Menu()->FindMarked());
	defaults.tabs = fTabs->Menu()->IndexOf(fTabs->Menu()->FindMarked()) == 1;
	defaults.toolbar = fToolbar->Value() == B_CONTROL_ON;
	defaults.deskbar = fDeskbar->Value() == B_CONTROL_ON;
	Site::SetDefaults(defaults);
}
