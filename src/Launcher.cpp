#include "Launcher.h"

#include <Application.h>
#include <Bitmap.h>
#include <Catalog.h>
#include <ControlLook.h>
#include <InterfaceDefs.h>
#include <LayoutBuilder.h>
#include <ListItem.h>
#include <ListView.h>
#include <Path.h>
#include <Roster.h>
#include <Mime.h>
#include <Screen.h>
#include <StringView.h>

#include <algorithm>
#include <ctype.h>

#include "Icon.h"
#include "Site.h"

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "Launcher"


static const uint32 kChoose = 'lcho';


class LauncherItem : public BListItem {
public:
	LauncherItem(const char* name, const char* id, BBitmap* icon, float iconSize)
		:
		fName(name),
		fID(id),
		fIcon(icon),
		fIconSize(iconSize),
		fPressed(false)
	{
	}

	virtual ~LauncherItem()
	{
		delete fIcon;
	}

	virtual void Update(BView* owner, const BFont* font)
	{
		BListItem::Update(owner, font);
		SetHeight(std::max(Height(), fIconSize + 14));
	}

	// drawn as a button, so it's plain that one click will do
	virtual void DrawItem(BView* owner, BRect frame, bool complete)
	{
		rgb_color panel = ui_color(B_PANEL_BACKGROUND_COLOR);
		rgb_color base = IsSelected() ? ui_color(B_LIST_SELECTED_BACKGROUND_COLOR)
			: ui_color(B_CONTROL_BACKGROUND_COLOR);
		owner->SetLowColor(panel);
		owner->FillRect(frame, B_SOLID_LOW);

		uint32 flags = 0;
		if (IsSelected()) {
			flags = BControlLook::B_FOCUSED
				| (fPressed ? BControlLook::B_ACTIVATED : BControlLook::B_HOVER);
		}
		BRect rect = frame.InsetByCopy(6, 3);
		BRect button = rect;
		be_control_look->DrawButtonFrame(owner, rect, button, base, panel, flags);
		be_control_look->DrawButtonBackground(owner, rect, button, base, flags);

		if (fIcon != NULL) {
			owner->SetDrawingMode(B_OP_ALPHA);
			owner->DrawBitmap(fIcon, BPoint(button.left + 8, button.top + 4));
		}
		if (IsSelected()) {
			owner->SetHighColor(ui_color(B_KEYBOARD_NAVIGATION_COLOR));
			owner->SetPenSize(2);
			owner->StrokeRect(button.InsetByCopy(1, 1));
			owner->SetPenSize(1);
		}
		owner->SetDrawingMode(B_OP_OVER);
		owner->SetHighColor(ui_color(IsSelected() ? B_LIST_SELECTED_ITEM_TEXT_COLOR
			: B_CONTROL_TEXT_COLOR));
		BFont font;
		owner->GetFont(&font);
		font.SetFace(IsSelected() ? B_BOLD_FACE : B_REGULAR_FACE);
		owner->SetFont(&font);
		font_height height;
		owner->GetFontHeight(&height);
		owner->DrawString(fName, BPoint(button.left + fIconSize + 18,
			(button.top + button.bottom + height.ascent - height.descent) / 2));
	}

	void SetPressed(bool pressed) { fPressed = pressed; }

	const BString& Name() const { return fName; }
	const BString& ID() const { return fID; }

private:
	BString		fName;
	BString		fID;
	BBitmap*	fIcon;
	float		fIconSize;
	bool		fPressed;
};


// the highlight follows the pointer and one click chooses
class ButtonList : public BListView {
public:
	ButtonList()
		:
		BListView("apps"),
		fDown(-1)
	{
		SetViewUIColor(B_PANEL_BACKGROUND_COLOR);
		SetLowUIColor(B_PANEL_BACKGROUND_COLOR);
	}

	virtual void MouseMoved(BPoint where, uint32 transit, const BMessage* drag)
	{
		int32 index = _RowAt(where);
		if (fDown >= 0) {
			// as with a button, sliding off lets go and sliding back takes hold
			_Press(fDown, index == fDown);
			return;
		}
		// not when the window appears under a resting pointer
		if (transit == B_INSIDE_VIEW && index >= 0 && index != CurrentSelection())
			Select(index);
	}

	virtual void MouseDown(BPoint where)
	{
		// only the main button chooses
		if ((Window()->CurrentMessage()->GetInt32("buttons", 0) & B_PRIMARY_MOUSE_BUTTON) == 0)
			return;
		fDown = _RowAt(where);
		if (fDown >= 0) {
			Select(fDown);
			_Press(fDown, true);
			SetMouseEventMask(B_POINTER_EVENTS);
		}
	}

	virtual void MouseUp(BPoint where)
	{
		int32 index = fDown;
		fDown = -1;
		if (index < 0)
			return;
		_Press(index, false);
		if (_RowAt(where) == index)
			Invoke();
	}

private:
	// IndexOf() looks only at the height
	int32 _RowAt(BPoint where)
	{
		return Bounds().Contains(where) ? IndexOf(where) : -1;
	}

	void _Press(int32 index, bool pressed)
	{
		((LauncherItem*)ItemAt(index))->SetPressed(pressed);
		InvalidateItem(index);
	}

	int32 fDown;
};


LauncherWindow::LauncherWindow()
	:
	BWindow(BRect(0, 0, 100, 100), "App Factory", B_BORDERED_WINDOW_LOOK,
		B_NORMAL_WINDOW_FEEL,
		B_AUTO_UPDATE_SIZE_LIMITS | B_CLOSE_ON_ESCAPE | B_CURRENT_WORKSPACE),
	fChoice(kMsgLauncherClosed)
{
	std::vector<Site> sites = Site::LoadAll();
	std::sort(sites.begin(), sites.end(), [](const Site& a, const Site& b) {
		return a.name.ICompare(b.name) < 0;
	});

	fList = new ButtonList();
	fList->SetInvocationMessage(new BMessage(kChoose));
	float size = be_control_look->ComposeIconSize(B_LARGE_ICON).width + 1;
	for (const Site& site : sites) {
		if (site.IsComplete()) {
			fItems.push_back(new LauncherItem(site.name, site.id,
				IconBitmap(site.IconPath(), size), size));
		}
	}
	app_info info;
	fItems.push_back(new LauncherItem(B_TRANSLATE("App Factory" B_UTF8_ELLIPSIS), "",
		be_app->GetAppInfo(&info) == B_OK ? IconBitmap(BPath(&info.ref), size) : NULL, size));

	fHint = new BStringView("hint", "");
	fHint->SetAlignment(B_ALIGN_CENTER);
	fHint->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));

	// tall enough for every row, up to a point
	BLayoutBuilder::Group<>(this, B_VERTICAL, 0)
		.SetInsets(0)
		.Add(fHint)
		.Add(fList);
	fHint->Hide();
	_Filter();
	// rows have no height until the list is attached
	float height = fItems.size() * (size + 15);
	BRect screen = BScreen(this).Frame();
	fList->SetExplicitMinSize(BSize(be_plain_font->Size() * 24,
		std::min(height, screen.Height() * 0.6f)));
	fList->MakeFocus();

	// centering first gives the window its size
	CenterOnScreen();
	BPoint mouse;
	uint32 buttons;
	if (get_mouse(&mouse, &buttons) == B_OK) {
		// slid back inside the screen by hand: MoveOnScreen() would center it
		BRect screen = BScreen(this).Frame().InsetByCopy(2, 2);
		float left = mouse.x - Frame().Width() / 2;
		float top = mouse.y - Frame().Height() / 2;
		MoveTo(std::max(screen.left, std::min(left, screen.right - Frame().Width())),
			std::max(screen.top, std::min(top, screen.bottom - Frame().Height())));
	}
}


LauncherWindow::~LauncherWindow()
{
	// the list deletes what it holds, so give it nothing
	fList->RemoveItems(0, fList->CountItems());
	for (LauncherItem* item : fItems)
		delete item;
}


void
LauncherWindow::DispatchMessage(BMessage* message, BHandler* handler)
{
	const char* bytes;
	if (message->what == B_KEY_DOWN && message->FindString("bytes", &bytes) == B_OK) {
		if (bytes[0] == B_ENTER || (bytes[0] == B_SPACE && fTyped.IsEmpty())) {
			_Choose();
			return;
		}
		if (bytes[0] == B_ESCAPE && !fTyped.IsEmpty()) {
			fTyped = "";
			_Filter();
			return;
		}
		if (bytes[0] == B_BACKSPACE) {
			fTyped.TruncateChars(fTyped.CountChars() - 1);
			_Filter();
			return;
		}
		// letters narrow the list to the apps with them in their names
		if (isprint((uint8)bytes[0]) || (uint8)bytes[0] >= 0x80) {
			if (bytes[0] != B_SPACE || !fTyped.EndsWith(" "))
				fTyped << bytes;
			_Filter();
			return;
		}
	}
	BWindow::DispatchMessage(message, handler);
}


void
LauncherWindow::MessageReceived(BMessage* message)
{
	if (message->what == kChoose)
		_Choose();
	else
		BWindow::MessageReceived(message);
}


void
LauncherWindow::WindowActivated(bool active)
{
	if (!active)
		PostMessage(B_QUIT_REQUESTED);
}


bool
LauncherWindow::QuitRequested()
{
	be_app_messenger.SendMessage(&fChoice);
	return true;
}


void
LauncherWindow::_Filter()
{
	fList->RemoveItems(0, fList->CountItems());
	for (LauncherItem* item : fItems) {
		bool factory = item->ID().IsEmpty();
		if (fTyped.IsEmpty() ? true : (!factory && item->Name().IFindFirst(fTyped) >= 0))
			fList->AddItem(item);
	}
	fList->Select(0);
	fList->ScrollToSelection();

	fHint->SetText(fTyped);
	if (fTyped.IsEmpty() == !fHint->IsHidden())
		fTyped.IsEmpty() ? fHint->Hide() : fHint->Show();
}


void
LauncherWindow::_Choose()
{
	LauncherItem* item = (LauncherItem*)fList->ItemAt(fList->CurrentSelection());
	if (item == NULL)
		return;
	if (item->ID().IsEmpty())
		fChoice.AddBool("factory", true);
	else
		fChoice.AddString("id", item->ID());
	PostMessage(B_QUIT_REQUESTED);
}
