#include "Updater.h"

#include <Alert.h>
#include <Autolock.h>
#include <Box.h>
#include <Button.h>
#include <Catalog.h>
#include <Directory.h>
#include <File.h>
#include <FindDirectory.h>
#include <LayoutBuilder.h>
#include <Locker.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <Message.h>
#include <Messenger.h>
#include <Notification.h>
#include <Path.h>
#include <PopUpMenu.h>
#include <String.h>
#include <StringView.h>
#include <TextView.h>
#include <Url.h>

#include <time.h>

#include "Updates.h"

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "Updater"


static const uint32 kChanged = 'upCh';
static const uint32 kCheckNow = 'upNw';
static const uint32 kFinished = 'upFn';
static const int32 kDefaultDays = 7;

static BLocker sLock("updater");
static BString sName;
static BString sRepository;
static BString sVersion;
static bool sChecking = false;
static BMessenger sBox;


struct Saved {
	int32	days = kDefaultDays;
	int64	last = 0;
	BString	notified;
	bool	asked = false;
};


static BPath
SavedPath()
{
	BPath path;
	find_directory(B_USER_SETTINGS_DIRECTORY, &path, true);
	path.Append(sName.String());
	create_directory(path.Path(), 0755);
	path.Append("updates");
	return path;
}


static bool
Load(Saved& saved)
{
	BFile file(SavedPath().Path(), B_READ_ONLY);
	BMessage message;
	if (file.InitCheck() != B_OK || message.Unflatten(&file) != B_OK)
		return false;
	saved.days = message.GetInt32("days", kDefaultDays);
	saved.last = message.GetInt64("last", 0);
	saved.notified = message.GetString("notified", "");
	saved.asked = message.GetBool("asked", false);
	return true;
}


static void
Save(const Saved& saved)
{
	BMessage message;
	message.AddInt32("days", saved.days);
	message.AddInt64("last", saved.last);
	message.AddString("notified", saved.notified);
	message.AddBool("asked", saved.asked);
	BFile file(SavedPath().Path(), B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
	if (file.InitCheck() == B_OK)
		message.Flatten(&file);
}


static BString
LastChecked(int64 last)
{
	if (last == 0)
		return B_TRANSLATE("Last checked: never");
	char text[64];
	time_t when = last;
	strftime(text, sizeof(text), "%Y-%m-%d %H:%M", localtime(&when));
	BString line(B_TRANSLATE("Last checked: %when%"));
	line.ReplaceFirst("%when%", text);
	return line;
}


// sure that the person knows what a check sends before the first one
static void
AskFirst(Saved& saved)
{
	BString text(B_TRANSLATE("Look for a newer version of %app% from time to time?\n\n"
		"This asks GitHub for the list of releases. It sends only the program's name and "
		"version: no personal details. GitHub can see your internet address, as any website "
		"can. Nothing is downloaded or installed, and you can change this in the "
		"preferences."));
	text.ReplaceFirst("%app%", sName);
	BAlert* alert = new BAlert("update", text, B_TRANSLATE("Never"),
		B_TRANSLATE("Every week"), B_TRANSLATE("Every day"), B_WIDTH_AS_USUAL,
		B_OFFSET_SPACING, B_INFO_ALERT);
	alert->SetShortcut(0, B_ESCAPE);
	int32 choice = alert->Go();
	saved.days = choice == 0 ? 0 : choice == 1 ? 7 : 1;
	saved.asked = true;
	Save(saved);
}


static void
Announce(const BString& tag, const BString& url)
{
	BNotification notification(B_INFORMATION_NOTIFICATION);
	notification.SetGroup(sName);
	BString title(B_TRANSLATE("A new version of %app% is out"));
	title.ReplaceFirst("%app%", sName);
	notification.SetTitle(title);
	BString text(B_TRANSLATE("%tag% is available. Click to open the download page."));
	text.ReplaceFirst("%tag%", tag);
	notification.SetContent(text);
	notification.SetOnClickApp("application/x-vnd.Be.URL.https");
	notification.AddOnClickArg(url);
	notification.Send();
}


static void
Check(bool manual)
{
	Saved saved;
	Load(saved);
	BString tag, url;
	bool newer = false;
	BString agent(sName);
	agent << "/" << sVersion;
	status_t status = CheckForUpdate(sRepository, agent, sVersion, tag, url, newer);
	if (status == B_OK) {
		saved.last = time(NULL);
		if (newer && !manual && saved.notified != tag)
			Announce(tag, url);
		if (newer)
			saved.notified = tag;
		Save(saved);
	}

	if (manual) {
		if (status != B_OK) {
			(new BAlert("update", B_TRANSLATE("Couldn't reach GitHub to look for a newer "
				"version."), B_TRANSLATE("OK"), NULL, NULL, B_WIDTH_AS_USUAL,
				B_WARNING_ALERT))->Go();
		} else if (!newer) {
			BString text(B_TRANSLATE("%app% %version% is the newest version."));
			text.ReplaceFirst("%app%", sName);
			text.ReplaceFirst("%version%", sVersion);
			(new BAlert("update", text, B_TRANSLATE("OK")))->Go();
		} else {
			BString text(B_TRANSLATE("A newer version is out: %tag%. You have %version%."));
			text.ReplaceFirst("%tag%", tag);
			text.ReplaceFirst("%version%", sVersion);
			BAlert* alert = new BAlert("update", text, B_TRANSLATE("Not now"),
				B_TRANSLATE("Open the download page"));
			alert->SetShortcut(0, B_ESCAPE);
			if (alert->Go() == 1)
				BUrl(url.String(), false).OpenWithPreferredApplication();
		}
	}
	BAutolock lock(sLock);
	sChecking = false;
	if (sBox.IsValid())
		sBox.SendMessage(kFinished);
}


static int32
Run(void* data)
{
	bool manual = data != NULL;
	Saved saved;
	bool known = Load(saved);
	if (!manual) {
		if (!known || !saved.asked)
			AskFirst(saved);
		if (saved.days == 0 || time(NULL) - saved.last < (int64)saved.days * 24 * 3600) {
			BAutolock lock(sLock);
			sChecking = false;
			return 0;
		}
	}
	Check(manual);
	return 0;
}


static void
Begin(bool manual)
{
	BAutolock lock(sLock);
	if (sChecking || sName.IsEmpty())
		return;
	sChecking = true;
	thread_id thread = spawn_thread(Run, "update check", B_LOW_PRIORITY,
		manual ? (void*)1 : NULL);
	if (thread < 0 || resume_thread(thread) != B_OK)
		sChecking = false;
}


// the "Updates" section of the preferences
class UpdatesBox : public BBox {
public:
	UpdatesBox()
		:
		BBox("updates")
	{
		SetLabel(B_TRANSLATE("Updates"));
		Saved saved;
		Load(saved);

		BPopUpMenu* menu = new BPopUpMenu("days");
		const char* labels[] = { B_TRANSLATE("Every day"), B_TRANSLATE("Every week"),
			B_TRANSLATE("Every month"), B_TRANSLATE("Never") };
		const int32 days[] = { 1, 7, 30, 0 };
		for (int32 i = 0; i < 4; i++) {
			BMessage* message = new BMessage(kChanged);
			message->AddInt32("days", days[i]);
			BMenuItem* item = new BMenuItem(labels[i], message);
			menu->AddItem(item);
			if (days[i] == saved.days)
				item->SetMarked(true);
		}
		if (menu->FindMarked() == NULL)
			menu->ItemAt(1)->SetMarked(true);
		fDays = new BMenuField("daysfield", B_TRANSLATE("Look for a newer version:"), menu);
		fCheck = new BButton("check", B_TRANSLATE("Check now"), new BMessage(kCheckNow));
		fLast = new BStringView("last", LastChecked(saved.last));

		BTextView* note = new BTextView("note");
		BString text(B_TRANSLATE("%app% asks GitHub for the list of releases and tells you in "
			"a notification when a newer one is out. It never downloads or installs "
			"anything. GitHub sees your internet address and the name and version of the "
			"program, nothing else."));
		text.ReplaceFirst("%app%", sName);
		note->SetText(text.String());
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

		BLayoutBuilder::Group<>(this, B_VERTICAL, B_USE_HALF_ITEM_SPACING)
			.SetInsets(B_USE_DEFAULT_SPACING, be_plain_font->Size() * 1.8f,
				B_USE_DEFAULT_SPACING, B_USE_DEFAULT_SPACING)
			.Add(fDays)
			.AddGroup(B_HORIZONTAL)
				.Add(fLast)
				.AddGlue()
				.Add(fCheck)
			.End()
			.Add(note);
	}

	virtual void AttachedToWindow()
	{
		BBox::AttachedToWindow();
		fDays->Menu()->SetTargetForItems(this);
		fCheck->SetTarget(this);
		BAutolock lock(sLock);
		sBox = BMessenger(this);
	}

	virtual void DetachedFromWindow()
	{
		BAutolock lock(sLock);
		sBox = BMessenger();
		BBox::DetachedFromWindow();
	}

	virtual void MessageReceived(BMessage* message)
	{
		switch (message->what) {
			case kChanged:
				Updater::SetDays(message->GetInt32("days", kDefaultDays));
				break;
			case kCheckNow:
				Updater::CheckNow();
				break;
			case kFinished:
			{
				Saved saved;
				Load(saved);
				fLast->SetText(LastChecked(saved.last).String());
				break;
			}
			default:
				BBox::MessageReceived(message);
		}
	}

private:
	BMenuField*		fDays;
	BButton*		fCheck;
	BStringView*	fLast;
};


namespace Updater {

void
Start(const char* appName, const char* repository, const char* version)
{
	sName = appName;
	sRepository = repository;
	sVersion = version;
	Begin(false);
}


void
CheckNow()
{
	Begin(true);
}


int32
Days()
{
	Saved saved;
	Load(saved);
	return saved.days;
}


void
SetDays(int32 days)
{
	Saved saved;
	Load(saved);
	saved.days = days;
	saved.asked = true;
	Save(saved);
}


BBox*
PreferencesBox()
{
	return new UpdatesBox();
}

}	// namespace Updater
