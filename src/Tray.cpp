// The Deskbar item: a menu of the apps. Deskbar loads it from the program itself.
#include "Tray.h"

#include <Application.h>
#include <Bitmap.h>
#include <Catalog.h>
#include <ControlLook.h>
#include <Deskbar.h>
#include <Entry.h>
#include <MenuItem.h>
#include <Mime.h>
#include <PopUpMenu.h>
#include <Roster.h>
#include <SeparatorItem.h>
#include <View.h>
#include <image.h>

#include <algorithm>

#include "Icon.h"
#include "Site.h"

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "Tray"


static const char* const kSignature = "application/x-vnd.OJDorson-AppFactory";
static const char* const kName = "AppFactory";
static const uint32 kLaunch = 'tlch';
static const uint32 kShow = 'tshw';
static const uint32 kHide = 'thid';


// inside Deskbar this is not the current program, so ask where this code came from
static status_t
ProgramRef(entry_ref& ref)
{
	image_info info;
	int32 cookie = 0;
	while (get_next_image_info(B_CURRENT_TEAM, &cookie, &info) == B_OK) {
		addr_t here = (addr_t)&ProgramRef;
		if (here >= (addr_t)info.text && here < (addr_t)info.text + info.text_size)
			return get_ref_for_path(info.name, &ref);
	}
	return B_ENTRY_NOT_FOUND;
}


class IconItem : public BMenuItem {
public:
	IconItem(const Site& site, float size)
		:
		BMenuItem(site.name, _Message(site.id)),
		fIcon(IconBitmap(site.IconPath(), size)),
		fSize(size)
	{
	}

	virtual ~IconItem()
	{
		delete fIcon;
	}

	virtual void GetContentSize(float* width, float* height)
	{
		BMenuItem::GetContentSize(width, height);
		*width += fSize + 6;
		*height = std::max(*height, fSize);
	}

	virtual void DrawContent()
	{
		BPoint location = ContentLocation();
		if (fIcon != NULL) {
			Menu()->SetDrawingMode(B_OP_ALPHA);
			Menu()->DrawBitmap(fIcon, location);
			Menu()->SetDrawingMode(B_OP_OVER);
		}
		float width, height;
		BMenuItem::GetContentSize(&width, &height);
		Menu()->MovePenTo(location.x + fSize + 6,
			location.y + std::max(0.0f, (fSize - height) / 2));
		BMenuItem::DrawContent();
	}

private:
	// Without this, the class's table of functions points at the one in libbe, which
	// RenkuOS doesn't have under this name, and the app won't start there.
	virtual void _OldSetShortcut(char, uint32)
	{
	}

	static BMessage* _Message(const BString& id)
	{
		BMessage* message = new BMessage(kLaunch);
		message->AddString("id", id);
		return message;
	}

	BBitmap*	fIcon;
	float		fSize;
};


static BPopUpMenu*
AppsMenu()
{
	std::vector<Site> sites = Site::LoadAll();
	std::sort(sites.begin(), sites.end(), [](const Site& a, const Site& b) {
		return a.name.ICompare(b.name) < 0;
	});

	BPopUpMenu* menu = new BPopUpMenu("apps", false, false);
	menu->SetFont(be_plain_font);
	BSize size = be_control_look->ComposeIconSize(B_MINI_ICON);
	for (const Site& site : sites) {
		if (site.IsComplete())
			menu->AddItem(new IconItem(site, size.width + 1));
	}
	if (menu->CountItems() > 0)
		menu->AddItem(new BSeparatorItem());
	menu->AddItem(new BMenuItem(B_TRANSLATE("AppFactory" B_UTF8_ELLIPSIS),
		new BMessage(kShow)));
	return menu;
}


class _EXPORT FactoryTrayView : public BView {
public:
	FactoryTrayView(BRect frame)
		:
		BView(frame, kName, B_FOLLOW_NONE, B_WILL_DRAW),
		fIcon(NULL)
	{
	}

	FactoryTrayView(BMessage* archive)
		:
		BView(archive),
		fIcon(NULL)
	{
	}

	virtual ~FactoryTrayView()
	{
		delete fIcon;
	}

	static BArchivable* Instantiate(BMessage* archive);

	virtual status_t Archive(BMessage* archive, bool deep = true) const
	{
		status_t status = BView::Archive(archive, deep);
		if (status == B_OK)
			status = archive->AddString("add_on", kSignature);
		return status;
	}

	virtual void AttachedToWindow()
	{
		AdoptParentColors();
		SetToolTip("AppFactory");
		entry_ref ref;
		if (ProgramRef(ref) == B_OK)
			fIcon = IconBitmap(BPath(&ref), Bounds().Width() + 1);
	}

	virtual void Draw(BRect)
	{
		if (fIcon == NULL)
			return;
		SetDrawingMode(B_OP_ALPHA);
		DrawBitmap(fIcon, B_ORIGIN);
	}

	virtual void MouseDown(BPoint where)
	{
		BPopUpMenu* menu = AppsMenu();
		menu->AddItem(new BSeparatorItem());
		menu->AddItem(new BMenuItem(B_TRANSLATE("Remove from Deskbar"), new BMessage(kHide)));
		menu->SetTargetForItems(this);
		menu->SetAsyncAutoDestruct(true);

		ConvertToScreen(&where);
		menu->Go(where, true, true, ConvertToScreen(Bounds()), true);
	}

	virtual void MessageReceived(BMessage* message)
	{
		entry_ref ref;
		if (message->what == kHide && ProgramRef(ref) == B_OK) {
			// removing it from here would pull the view out from under its own menu
			const char* args[] = { "--untray" };
			be_roster->Launch(&ref, 1, args);
		} else if ((message->what == kLaunch || message->what == kShow)
			&& ProgramRef(ref) == B_OK) {
			const char* args[] = { "--launch", message->GetString("id", "") };
			be_roster->Launch(&ref, message->what == kLaunch ? 2 : 0, args);
		} else
			BView::MessageReceived(message);
	}

private:
	BBitmap*	fIcon;
};


BArchivable*
FactoryTrayView::Instantiate(BMessage* archive)
{
	if (!validate_instantiation(archive, "FactoryTrayView"))
		return NULL;
	return new FactoryTrayView(archive);
}


extern "C" _EXPORT BView*
instantiate_deskbar_item(float maxWidth, float maxHeight)
{
	return new FactoryTrayView(BRect(0, 0, maxHeight - 1, maxHeight - 1));
}


bool
TrayShown()
{
	return BDeskbar().HasItem(kName);
}


void
TrayShow(bool show)
{
	BDeskbar deskbar;
	if (!show) {
		deskbar.RemoveItem(kName);
		return;
	}
	app_info info;
	if (!deskbar.HasItem(kName) && be_app->GetAppInfo(&info) == B_OK) {
		int32 id;
		deskbar.AddItem(&info.ref, &id);
	}
}
