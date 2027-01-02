#include "MainWindow.h"

#include <Alert.h>
#include <Application.h>
#include <Bitmap.h>
#include <Button.h>
#include <Catalog.h>
#include <CheckBox.h>
#include <ControlLook.h>
#include <Entry.h>
#include <FilePanel.h>
#include <FindDirectory.h>
#include <LayoutBuilder.h>
#include <MenuBar.h>
#include <SpaceLayoutItem.h>
#include <ListView.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <PopUpMenu.h>
#include <ScrollView.h>
#include <TextControl.h>

#include <algorithm>
#include <unistd.h>

#include "AddonsWindow.h"
#include "Preferences.h"
#include "Updater.h"
#include "Icon.h"
#include "KeepWindow.h"
#include "Login.h"
#include "OpenGuide.h"
#include "Tray.h"

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "MainWindow"


static const uint32 kSelected = 'slct';
static const uint32 kNew = 'newa';
static const uint32 kRemove = 'remv';
static const uint32 kOpen = 'open';
static const uint32 kChanged = 'chng';
static const uint32 kChoose = 'chos';
static const uint32 kFetch = 'ftch';
static const uint32 kFetched = 'ftcd';
static const uint32 kLogin = 'lgin';
static const uint32 kAddons = 'adon';
static const uint32 kKeep = 'keep';
static const uint32 kGuide = 'guid';
static const uint32 kPreferences = 'pref';
static const uint32 kCheckUpdates = 'cupd';


class SiteItem : public BListItem {
public:
	SiteItem(const Site& site)
		:
		fName(site.name),
		fIcon(IconBitmap(site.IconPath(), 32))
	{
	}

	virtual ~SiteItem()
	{
		delete fIcon;
	}

	virtual void Update(BView* owner, const BFont* font)
	{
		BListItem::Update(owner, font);
		SetHeight(std::max(36.0f, Height() + 8));
	}

	virtual void DrawItem(BView* view, BRect frame, bool complete)
	{
		view->SetLowUIColor(IsSelected()
			? B_LIST_SELECTED_BACKGROUND_COLOR : B_LIST_BACKGROUND_COLOR);
		view->FillRect(frame, B_SOLID_LOW);
		if (fIcon != NULL) {
			view->SetDrawingMode(B_OP_ALPHA);
			view->DrawBitmap(fIcon, BPoint(frame.left + 4,
				frame.top + (frame.Height() - 31) / 2));
			view->SetDrawingMode(B_OP_COPY);
		}
		font_height height;
		view->GetFontHeight(&height);
		view->SetHighUIColor(IsSelected()
			? B_LIST_SELECTED_ITEM_TEXT_COLOR : B_LIST_ITEM_TEXT_COLOR);
		view->DrawString(fName, BPoint(frame.left + 44,
			frame.top + (frame.Height() + height.ascent - height.descent) / 2));
	}

private:
	BString		fName;
	BBitmap*	fIcon;
};


// shows the app's icon; an image or application dropped on it replaces it
static BTextControl*
TextControl(const char* label)
{
	BTextControl* control = new BTextControl(label, "", new BMessage(kChanged));
	control->SetExplicitMinSize(BSize(be_plain_font->Size() * 24, B_SIZE_UNSET));
	return control;
}


class IconView : public BView {
public:
	IconView()
		:
		BView("icon", B_WILL_DRAW),
		fBitmap(NULL)
	{
		SetViewUIColor(B_PANEL_BACKGROUND_COLOR);
		// the icon inside a frame, which shows where one can be dropped
		SetExplicitSize(BSize(76, 76));
		SetExplicitAlignment(BAlignment(B_ALIGN_RIGHT, B_ALIGN_VERTICAL_CENTER));
		SetToolTip(B_TRANSLATE("Drag a picture or a file here to use its icon"));
	}

	virtual ~IconView()
	{
		delete fBitmap;
	}

	void SetBitmap(BBitmap* bitmap)
	{
		delete fBitmap;
		fBitmap = bitmap;
		Invalidate();
	}

	virtual void Draw(BRect update)
	{
		BRect frame = Bounds();
		rgb_color base = ui_color(B_PANEL_BACKGROUND_COLOR);
		be_control_look->DrawTextControlBorder(this, frame, update, base);
		SetHighUIColor(B_DOCUMENT_BACKGROUND_COLOR);
		FillRect(frame);
		if (fBitmap == NULL)
			return;
		SetDrawingMode(B_OP_ALPHA);
		DrawBitmap(fBitmap, BPoint(6, 6));
		SetDrawingMode(B_OP_COPY);
	}

private:
	BBitmap*	fBitmap;
};


static BCheckBox*
CheckBox(const char* label)
{
	return new BCheckBox(label, new BMessage(kChanged));
}


MainWindow::MainWindow()
	:
	BWindow(BRect(100, 100, 700, 450), B_TRANSLATE_SYSTEM_NAME("AppFactory"),
		B_TITLED_WINDOW, B_AUTO_UPDATE_SIZE_LIMITS | B_QUIT_ON_WINDOW_CLOSE),
	fPanel(NULL)
{
	fList = new BListView("apps");
	fList->SetSelectionMessage(new BMessage(kSelected));
	fList->SetInvocationMessage(new BMessage(kOpen));
	BScrollView* scroll = new BScrollView("scroll", fList, 0, false, true);
	scroll->SetExplicitMinSize(BSize(be_plain_font->Size() * 15, B_SIZE_UNSET));

	BPopUpMenu* menu = new BPopUpMenu("links");
	const char* labels[] = { "Firefox", B_TRANSLATE("Preferred browser"),
		B_TRANSLATE("This app") };
	for (int32 i = 0; i < 3; i++)
		menu->AddItem(new BMenuItem(labels[i], new BMessage(kChanged)));

	BPopUpMenu* same = new BPopUpMenu("same");
	same->AddItem(new BMenuItem(B_TRANSLATE("New window"), new BMessage(kChanged)));
	same->AddItem(new BMenuItem(B_TRANSLATE("New tab"), new BMessage(kChanged)));

	fName = TextControl(B_TRANSLATE("Name:"));
	fURL = TextControl(B_TRANSLATE("URL:"));
	fLinks = new BMenuField(B_TRANSLATE("Links out of the app:"), menu);
	fTabs = new BMenuField(B_TRANSLATE("Same-site links open in:"), same);
	fToolbar = CheckBox(B_TRANSLATE("Show toolbar"));
	fDeskbar = CheckBox(B_TRANSLATE("Add to Deskbar's Applications menu"));
	fLogin = new BButton(B_TRANSLATE("Use existing Firefox login" B_UTF8_ELLIPSIS),
		new BMessage(kLogin));
	fAddons = new BButton(B_TRANSLATE("Use add-ons" B_UTF8_ELLIPSIS), new BMessage(kAddons));
	fKeep = new BButton(B_TRANSLATE("In-app sites" B_UTF8_ELLIPSIS), new BMessage(kKeep));

	float square = be_plain_font->Size() * 2.5f;
	BButton* add = new BButton("+", new BMessage(kNew));
	add->SetToolTip(B_TRANSLATE("New website"));
	add->SetExplicitSize(BSize(square, square));
	fRemove = new BButton("-", new BMessage(kRemove));
	fRemove->SetToolTip(B_TRANSLATE("Remove website" B_UTF8_ELLIPSIS));
	fRemove->SetExplicitSize(BSize(square, square));

	fIcon = new IconView();
	fChoose = new BButton(B_TRANSLATE("Choose" B_UTF8_ELLIPSIS), new BMessage(kChoose));
	fFetch = new BButton(B_TRANSLATE("From site"), new BMessage(kFetch));
	fOpen = new BButton(B_TRANSLATE("Open"), new BMessage(kOpen));

	fName->SetAlignment(B_ALIGN_RIGHT, B_ALIGN_LEFT);
	fURL->SetAlignment(B_ALIGN_RIGHT, B_ALIGN_LEFT);
	fTabs->SetAlignment(B_ALIGN_RIGHT);
	fLinks->SetAlignment(B_ALIGN_RIGHT);

	BButton* stretched[] = { fLogin, fAddons, fKeep, fFetch, fChoose };
	for (BButton* button : stretched)
		button->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));

	BMenuBar* bar = new BMenuBar("menu");
	BMenuItem* about;
	BLayoutBuilder::Menu<>(bar)
		.AddMenu(B_TRANSLATE("App"))
			.AddItem(B_TRANSLATE("About AppFactory"), B_ABOUT_REQUESTED).GetItem(about)
			.AddItem(B_TRANSLATE("User guide"), kGuide)
			.AddItem(B_TRANSLATE("Check for updates" B_UTF8_ELLIPSIS), kCheckUpdates)
			.AddSeparator()
			.AddItem(B_TRANSLATE("Preferences" B_UTF8_ELLIPSIS), kPreferences, ',')
			.AddSeparator()
			.AddItem(B_TRANSLATE("Quit"), B_QUIT_REQUESTED, 'Q')
		.End()
		.AddMenu(B_TRANSLATE("Website"))
			.AddItem(B_TRANSLATE("New"), kNew, 'N')
			.AddItem(B_TRANSLATE("Open"), kOpen, 'O').GetItem(fOpenItem)
			.AddSeparator()
			.AddItem(B_TRANSLATE("Choose icon" B_UTF8_ELLIPSIS), kChoose).GetItem(fChooseItem)
			.AddItem(B_TRANSLATE("Get icon from site"), kFetch).GetItem(fFetchItem)
			.AddSeparator()
			.AddItem(B_TRANSLATE("Remove" B_UTF8_ELLIPSIS), kRemove).GetItem(fRemoveItem)
		.End()
	.End();
	about->SetTarget(be_app);

	BLayoutBuilder::Group<>(this, B_VERTICAL, 0)
		.Add(bar)
		.AddGroup(B_HORIZONTAL)
			.SetInsets(B_USE_WINDOW_INSETS)
			.AddGroup(B_VERTICAL)
				.Add(scroll)
				.AddGroup(B_HORIZONTAL, B_USE_SMALL_SPACING)
					.AddGlue()
					.Add(add)
					.Add(fRemove)
				.End()
			.End()
			.AddGroup(B_VERTICAL)
				.AddGrid(B_USE_DEFAULT_SPACING, B_USE_SMALL_SPACING)
					.AddTextControl(fName, 0, 0)
					.AddTextControl(fURL, 0, 1)
					.AddMenuField(fTabs, 0, 2)
					.AddMenuField(fLinks, 0, 3)
					.Add(fToolbar, 1, 4)
					.Add(fDeskbar, 1, 5)
					.Add(BSpaceLayoutItem::CreateVerticalStrut(B_USE_DEFAULT_SPACING), 1, 6)
					.Add(fLogin, 1, 7)
					.AddGroup(B_HORIZONTAL, B_USE_DEFAULT_SPACING, 1, 8)
						.Add(fAddons)
						.Add(fKeep)
					.End()
					.Add(fIcon, 0, 9)
					.AddGroup(B_HORIZONTAL, B_USE_DEFAULT_SPACING, 1, 9)
						.Add(fFetch)
						.Add(fChoose)
					.End()
				.End()
				.AddGlue()
				.AddGroup(B_HORIZONTAL)
					.AddGlue()
					.Add(fOpen)
				.End()
			.End()
		.End();

	SetDefaultButton(fOpen);

	_Reload(NULL);
	CenterOnScreen();
}


MainWindow::~MainWindow()
{
	delete fPanel;
}


bool
MainWindow::QuitRequested()
{
	_Apply();
	return true;
}


Site*
MainWindow::_Selected()
{
	int32 index = fList->CurrentSelection();
	return index >= 0 && index < (int32)fSites.size() ? &fSites[index] : NULL;
}


void
MainWindow::_Reload(const char* select)
{
	BString id(select);
	for (int32 i = fList->CountItems() - 1; i >= 0; i--)
		delete fList->RemoveItem(i);

	fSites = Site::LoadAll();
	std::sort(fSites.begin(), fSites.end(), [](const Site& a, const Site& b) {
		return a.name.ICompare(b.name) < 0;
	});

	int32 selected = 0;
	for (size_t i = 0; i < fSites.size(); i++) {
		fList->AddItem(new SiteItem(fSites[i]));
		if (fSites[i].id == id)
			selected = i;
	}
	fList->Select(selected);
	_ShowSelected();
}


void
MainWindow::_ShowSelected()
{
	Site* site = _Selected();
	BControl* controls[] = { fName, fURL, fKeep, fToolbar, fDeskbar, fLogin, fAddons,
		fChoose, fFetch, fRemove, fOpen };
	for (BControl* control : controls)
		control->SetEnabled(site != NULL);
	BMenuItem* items[] = { fChooseItem, fFetchItem, fRemoveItem };
	for (BMenuItem* item : items)
		item->SetEnabled(site != NULL);
	fLinks->SetEnabled(site != NULL);
	fTabs->SetEnabled(site != NULL);

	Site empty;
	const Site& shown = site != NULL ? *site : empty;
	fName->SetText(shown.name);
	fURL->SetText(shown.url);
	fLinks->Menu()->ItemAt(shown.links)->SetMarked(true);
	fTabs->Menu()->ItemAt(shown.tabs)->SetMarked(true);
	fToolbar->SetValue(shown.toolbar);
	fDeskbar->SetValue(site != NULL && shown.deskbar);
	fIcon->SetBitmap(site != NULL ? IconBitmap(shown.IconPath(), 64) : NULL);
	fOpenItem->SetEnabled(site != NULL && site->IsComplete());
	fOpen->SetEnabled(site != NULL && site->IsComplete());
	fLogin->SetEnabled(site != NULL && site->IsComplete());
}


void
MainWindow::_Apply()
{
	Site* site = _Selected();
	if (site == NULL)
		return;

	Site changed = *site;
	changed.name = fName->Text();
	changed.name.ReplaceAll('/', '-');
	changed.name.Trim();
	changed.url = fURL->Text();
	changed.url.Trim();
	if (!changed.url.IsEmpty() && changed.url.FindFirst("://") < 0)
		changed.url.Prepend("https://");
	changed.links = fLinks->Menu()->IndexOf(fLinks->Menu()->FindMarked());
	changed.tabs = fTabs->Menu()->IndexOf(fTabs->Menu()->FindMarked()) == 1;
	changed.toolbar = fToolbar->Value() == B_CONTROL_ON;
	changed.deskbar = fDeskbar->Value() == B_CONTROL_ON;

	// two apps can't share a launcher
	for (const Site& other : fSites) {
		if (other.id != changed.id && other.name.ICompare(changed.name) == 0)
			changed.name = site->name;
	}
	if (changed.name.IsEmpty() || Site::ReservedName(changed.name))
		changed.name = site->name;

	if (changed.name == site->name && changed.url == site->url
		&& changed.links == site->links && changed.tabs == site->tabs
		&& changed.toolbar == site->toolbar
		&& changed.deskbar == site->deskbar) {
		return;
	}

	bool relink = changed.name != site->name || changed.deskbar != site->deskbar
		|| changed.IsComplete() != site->IsComplete();
	bool newAddress = changed.url != site->url;
	bool renamed = changed.name != site->name;
	BString oldName = site->name;
	*site = changed;
	site->Save();
	if (relink)
		site->UpdateLaunchers(oldName);

	fURL->SetText(site->url);
	fName->SetText(site->name);
	fOpenItem->SetEnabled(site->IsComplete());
	fOpen->SetEnabled(site->IsComplete());
	fLogin->SetEnabled(site->IsComplete());
	if (renamed) {
		int32 index = fList->CurrentSelection();
		delete fList->RemoveItem(index);
		fList->AddItem(new SiteItem(*site), index);
		fList->Select(index);
	}

	bool wantIcon = !BEntry(site->IconPath().Path()).Exists();
	if (newAddress && site->IsComplete() && (wantIcon || Site::IsDefaultName(site->name)))
		_Fetch(*site, wantIcon);
}


struct FetchJob {
	BString		id;
	BString		url;
	BPath		icon;
	BMessenger	target;
};


static status_t
FetchThread(void* data)
{
	FetchJob* job = (FetchJob*)data;
	BMessage reply(kFetched);
	reply.AddString("id", job->id);
	BString name;
	reply.AddInt32("status", FetchIcon(job->url, job->icon, name));
	reply.AddString("name", name);
	job->target.SendMessage(&reply);
	delete job;
	return B_OK;
}


void
MainWindow::_Fetch(const Site& site, bool icon)
{
	FetchJob* job = new FetchJob{ site.id, site.url, icon ? site.IconPath() : BPath(),
		BMessenger(this) };
	resume_thread(spawn_thread(FetchThread, "fetch icon", B_NORMAL_PRIORITY, job));
}


// takes the site's own name, unless the user has given one or is typing it
void
MainWindow::_Name(Site& site, BString name)
{
	name.ReplaceAll('/', '-');
	name.TruncateChars(40);
	name.Trim();
	int32 index = &site - fSites.data();
	bool selected = index == fList->CurrentSelection();
	if (name.IsEmpty() || Site::ReservedName(name) || !Site::IsDefaultName(site.name)
		|| (selected && site.name != fName->Text())) {
		return;
	}
	BString oldName = site.name;
	site.name = Site::FreeName(name);
	site.Save();
	site.UpdateLaunchers(oldName);

	int32 current = fList->CurrentSelection();
	delete fList->RemoveItem(index);
	fList->AddItem(new SiteItem(site), index);
	fList->Select(current);
	if (selected)
		fName->SetText(site.name);
}


void
MainWindow::_IconChanged(Site& site)
{
	if (site.IsComplete()) {
		ApplyIcon(site.IconPath(), site.LauncherPath().Path());
		// the engine carries the icon too, so it is rebuilt at the next start
		BPath stamp;
		find_directory(B_USER_NONPACKAGED_DATA_DIRECTORY, &stamp);
		stamp.Append("AppFactory");
		stamp.Append(site.id);
		stamp.Append(".built-from");
		unlink(stamp.Path());
	}
	// only the icon changed; a reload would lose what's being typed
	int32 index = &site - fSites.data();
	int32 selected = fList->CurrentSelection();
	delete fList->RemoveItem(index);
	fList->AddItem(new SiteItem(site), index);
	if (index == selected) {
		fList->Select(index);
		fIcon->SetBitmap(IconBitmap(site.IconPath(), 64));
	}
}


static status_t
LaunchThread(void* data)
{
	Site* site = (Site*)data;
	status_t status = site->Launch();
	if (status != B_OK) {
		BString text(B_TRANSLATE("%app% could not be started: %error%"));
		text.ReplaceFirst("%app%", site->name);
		text.ReplaceFirst("%error%", strerror(status));
		(new BAlert("error", text, B_TRANSLATE("OK")))->Go();
	}
	delete site;
	return status;
}


static status_t
LoginThread(void* data)
{
	Site* site = (Site*)data;
	int32 cookies = 0;
	int32 passwords = 0;
	status_t status = CopyLogin(*site, cookies, passwords);
	BString text;
	if (status == B_OK) {
		text = B_TRANSLATE("Copied for %app%: %cookies% cookies, %passwords% saved passwords.");
		text.ReplaceFirst("%cookies%", BString() << cookies);
		text.ReplaceFirst("%passwords%", BString() << passwords);
	} else if (status == B_BUSY)
		text = B_TRANSLATE("Quit %app% first.");
	else {
		text = B_TRANSLATE("The login for %app% could not be copied: %error%");
		text.ReplaceFirst("%error%", strerror(status));
	}
	text.ReplaceFirst("%app%", site->name);
	(new BAlert("login", text, B_TRANSLATE("OK")))->Go();
	delete site;
	return status;
}


void
MainWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kSelected:
			_ShowSelected();
			break;

		case kChanged:
			_Apply();
			break;

		case kNew:
		{
			Site site = Site::Create();
			_Reload(site.id);
			fName->MakeFocus();
			fName->TextView()->SelectAll();
			break;
		}

		case kOpen:
			_Apply();
			if (Site* site = _Selected()) {
				resume_thread(spawn_thread(LaunchThread, "launch", B_NORMAL_PRIORITY,
					new Site(*site)));
			}
			break;

		case kAddons:
			_Apply();
			if (Site* site = _Selected())
				(new AddonsWindow(*site))->Show();
			break;

		case kPreferences:
			if (fPreferences.IsValid())
				fPreferences.SendMessage(B_SET_PROPERTY);
			else {
				PreferencesWindow* window = new PreferencesWindow(BMessenger(this));
				fPreferences = BMessenger(window);
				window->Show();
			}
			break;

		case kCheckUpdates:
			Updater::CheckNow();
			break;

		case kGuide:
			if (!OpenGuide("appfactory")) {
				(new BAlert("guide", B_TRANSLATE("The user guide is installed with the "
					"package, and isn't here."), B_TRANSLATE("OK")))->Go();
			}
			break;

		case kMsgGroup:
			_Apply();
			Site::SetGrouped(!Site::Grouped());
			break;

		case kMsgTray:
			TrayShow(!TrayShown());
			break;

		case kKeep:
			_Apply();
			if (Site* site = _Selected())
				(new KeepWindow(*site))->Show();
			break;

		// made from the command line
		case 'ncrt':
			_Apply();
			_Reload(message->GetString("id", NULL));
			break;

		// the add-ons or kept sites window wrote this app's settings
		case 'rlod':
			for (Site& site : fSites) {
				Site saved;
				if (Site::Load(site.id, saved)) {
					site.addons = saved.addons;
					site.removed = saved.removed;
					site.keep = saved.keep;
				}
			}
			break;

		case kLogin:
		{
			_Apply();
			Site* site = _Selected();
			if (site == NULL || !site->IsComplete())
				break;
			BString text(B_TRANSLATE("Copy the saved passwords and cookies for %domains% from "
				"Firefox? They replace the ones %app% has now."));
			text.ReplaceFirst("%domains%", LoginDomains(*site));
			text.ReplaceFirst("%app%", site->name);
			BAlert* alert = new BAlert("login", text, B_TRANSLATE("Cancel"),
				B_TRANSLATE("Copy"));
			alert->SetShortcut(0, B_ESCAPE);
			if (alert->Go() == 1) {
				resume_thread(spawn_thread(LoginThread, "copy login", B_NORMAL_PRIORITY,
					new Site(*site)));
			}
			break;
		}

		case kRemove:
		{
			Site* site = _Selected();
			if (site == NULL)
				break;
			BString text;
			if (site->IsRunning())
				text = B_TRANSLATE("Quit %app% before removing it.");
			else {
				text = B_TRANSLATE("Remove %app%? Its logins and history go to the Trash.");
			}
			text.ReplaceFirst("%app%", site->name);
			BAlert* alert = site->IsRunning()
				? new BAlert("remove", text, B_TRANSLATE("OK"))
				: new BAlert("remove", text, B_TRANSLATE("Cancel"), B_TRANSLATE("Remove"));
			alert->SetShortcut(0, B_ESCAPE);
			if (alert->Go() == 1) {
				site->Remove();
				_Reload(NULL);
			}
			break;
		}

		case kChoose:
		{
			if (fPanel == NULL) {
				BMessenger target(this);
				fPanel = new BFilePanel(B_OPEN_PANEL, &target, NULL, B_FILE_NODE, false);
			}
			fPanel->Show();
			break;
		}

		case B_SIMPLE_DATA:
		case B_REFS_RECEIVED:
		{
			entry_ref ref;
			Site* site = _Selected();
			if (site != NULL && message->FindRef("refs", &ref) == B_OK
				&& SetIconFrom(BPath(&ref).Path(), site->IconPath()) == B_OK) {
				_IconChanged(*site);
			}
			break;
		}

		case kFetch:
			_Apply();
			if (Site* site = _Selected())
				_Fetch(*site, true);
			break;

		case kFetched:
		{
			BString id = message->GetString("id", "");
			for (Site& site : fSites) {
				if (site.id != id)
					continue;
				_Name(site, message->GetString("name", ""));
				if (message->GetInt32("status", B_ERROR) == B_OK)
					_IconChanged(site);
			}
			break;
		}

		default:
			BWindow::MessageReceived(message);
	}
}
