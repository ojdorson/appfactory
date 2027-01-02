#include "Shortcut.h"

#include <Application.h>
#include <Button.h>
#include <GroupLayout.h>
#include <View.h>
#include <Catalog.h>
#include <Directory.h>
#include <Entry.h>
#include <File.h>
#include <FindDirectory.h>
#include <InterfaceDefs.h>
#include <LayoutBuilder.h>
#include <Path.h>
#include <Roster.h>
#include <String.h>
#include <StringView.h>

#include "LinkView.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "Shortcut"


static const uint32 kClear = 'sclr';
// in the order the Shortcuts add-on keeps them
static const uint32 kModifiers[] = { B_SHIFT_KEY, B_CONTROL_KEY, B_COMMAND_KEY, B_OPTION_KEY };
static const int32 kModifierCount = 4;


static BPath
SettingsPath()
{
	BPath path;
	find_directory(B_USER_SETTINGS_DIRECTORY, &path);
	path.Append("shortcuts_settings");
	return path;
}


static bool
IsOurs(const BMessage& spec)
{
	BString command(spec.GetString("command", ""));
	return command.EndsWith("AppFactory --menu") || command.EndsWith("AppFactory --ring");
}


// fails rather than replace a file that can't be read
static status_t
ReadSettings(BMessage& settings)
{
	BFile file(SettingsPath().Path(), B_READ_ONLY);
	if (file.InitCheck() == B_ENTRY_NOT_FOUND)
		return B_OK;
	if (file.InitCheck() != B_OK)
		return file.InitCheck();
	return settings.Unflatten(&file);
}


static bool
SameKeys(const BMessage& spec, int32 key, uint32 modifiers)
{
	if (spec.GetInt32("key", -1) != key)
		return false;
	for (int32 i = 0; i < kModifierCount; i++) {
		if ((spec.GetInt32("mcidx", i, 0) != 0) != ((modifiers & kModifiers[i]) != 0))
			return false;
	}
	return true;
}


// the modifiers are named for the key that produces them in this keymap
static BString
ModifierName(uint32 modifier)
{
	key_map* map = NULL;
	char* chars = NULL;
	get_key_map(&map, &chars);
	BString name;
	if (map != NULL) {
		uint32 code = modifier == B_SHIFT_KEY ? map->left_shift_key
			: modifier == B_CONTROL_KEY ? map->left_control_key
			: modifier == B_COMMAND_KEY ? map->left_command_key : map->left_option_key;
		name = code == 0x4b ? "Shift" : code == 0x5c ? "Ctrl" : code == 0x5d ? "Alt"
			: code == 0x66 || code == 0x67 ? "Win" : code == 0x3b ? "Caps Lock" : "";
	}
	free(map);
	free(chars);
	return name;
}


static BString
KeyName(int32 key)
{
	BString name;
	if (key >= B_F1_KEY && key <= B_F12_KEY) {
		name << "F" << key - B_F1_KEY + 1;
		return name;
	}
	// keys that type nothing have no name in the keymap
	static const struct { int32 key; const char* name; } kNamed[] = {
		{ B_PRINT_KEY, "Print Screen" }, { B_SCROLL_KEY, "Scroll Lock" },
		{ B_PAUSE_KEY, "Pause" }, { 0x1f, "Insert" }, { 0x20, "Home" }, { 0x21, "Page Up" },
		{ 0x34, "Delete" }, { 0x35, "End" }, { 0x36, "Page Down" }, { 0x57, "Up" },
		{ 0x61, "Left" }, { 0x62, "Down" }, { 0x63, "Right" }
	};
	for (const auto& named : kNamed) {
		if (named.key == key)
			return named.name;
	}

	key_map* map = NULL;
	char* chars = NULL;
	get_key_map(&map, &chars);
	if (map != NULL && key >= 0 && key < 128) {
		const char* bytes = chars + map->normal_map[key];
		name.SetTo(bytes + 1, bytes[0]);
	}
	free(map);
	free(chars);

	if (name == " ")
		return "Space";
	if (name.Length() == 0 || (uint8)name[0] <= 0x20) {
		name.SetToFormat("#%" B_PRIx32, key);
		return name;
	}
	return name.ToUpper();
}


static BString
CurrentKeys()
{
	BMessage settings, spec;
	ReadSettings(settings);
	for (int32 i = 0; settings.FindMessage("spec", i, &spec) == B_OK; i++) {
		if (!IsOurs(spec))
			continue;
		BString text;
		for (int32 m = 0; m < kModifierCount; m++) {
			if (spec.GetInt32("mcidx", m, 0) != 0)
				text << ModifierName(kModifiers[m]) << "+";
		}
		return text << KeyName(spec.GetInt32("key", 0));
	}
	return B_TRANSLATE("None");
}


BString
LauncherKeys()
{
	return CurrentKeys();
}


static BMessage
MakeSpec(const char* program, const char* option, int32 key, uint32 modifiers)
{
	BMessage spec;
	spec.AddString("class", "ShortcutsSpec");
	BString command;
	command << program << " " << option;
	spec.AddString("command", command);
	spec.AddInt32("key", key);

	BMessage tester;
	tester.AddString("class", "MinMatchFieldTester");
	for (int32 i = 0; i < kModifierCount; i++) {
		bool held = (modifiers & kModifiers[i]) != 0;
		spec.AddInt32("mcidx", held ? 1 : 0);
		BMessage bits;
		bits.AddString("class", "HasBitsFieldTester");
		bits.AddInt32("rqBits", held ? kModifiers[i] : 0);
		bits.AddInt32("fbBits", held ? 0 : kModifiers[i]);
		tester.AddMessage("mSlave", &bits);
	}
	tester.AddInt32("mMin", kModifierCount);
	spec.AddMessage("modtester", &tester);

	BMessage actuator;
	actuator.AddString("class", "LaunchCommandActuator");
	actuator.AddString("largv", program);
	actuator.AddString("largv", option);
	spec.AddMessage("act", &actuator);
	return spec;
}


// written beside it and renamed, so a failure can't truncate it
static status_t
WriteSettings(const BMessage& settings)
{
	BPath path = SettingsPath();
	BString temporary(path.Path());
	temporary << ".new";
	BFile file(temporary, B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
	status_t status = file.InitCheck();
	if (status == B_OK)
		status = settings.Flatten(&file);
	file.Unset();
	if (status == B_OK && rename(temporary, path.Path()) != 0)
		status = B_ERROR;
	return status;
}


// replaces our entry and leaves the others alone; key < 0 just removes ours
static status_t
SetKeys(int32 key, uint32 modifiers)
{
	BMessage settings, spec;
	status_t status = ReadSettings(settings);
	if (status != B_OK)
		return status;

	for (int32 i = 0; settings.FindMessage("spec", i, &spec) == B_OK; i++) {
		if (IsOurs(spec)) {
			settings.RemoveData("spec", i--);
		} else if (key >= 0 && SameKeys(spec, key, modifiers))
			return B_NAME_IN_USE;
	}

	if (key >= 0) {
		app_info info;
		status = be_app->GetAppInfo(&info);
		if (status != B_OK)
			return status;
		BMessage ours = MakeSpec(BPath(&info.ref).Path(), "--ring", key, modifiers);
		settings.AddMessage("spec", &ours);
	}

	return WriteSettings(settings);
}


// older versions could set the entry to a list launcher, which is gone
void
UseRingEntry()
{
	BMessage settings, spec;
	if (ReadSettings(settings) != B_OK)
		return;
	bool changed = false;
	for (int32 i = 0; settings.FindMessage("spec", i, &spec) == B_OK; i++) {
		BString command(spec.GetString("command", ""));
		if (!command.EndsWith("AppFactory --menu"))
			continue;
		command.Truncate(command.Length() - 6);
		command << "--ring";
		BMessage actuator;
		spec.FindMessage("act", &actuator);
		spec.ReplaceString("command", command);
		actuator.ReplaceString("largv", 1, "--ring");
		spec.ReplaceMessage("act", &actuator);
		settings.ReplaceMessage("spec", i, &spec);
		changed = true;
	}
	if (changed)
		WriteSettings(settings);
}


static const char* const kRadLauncher = "application/x-vnd.OJDorson-RadLauncher";


static bool
RadLauncherInstalled()
{
	entry_ref ref;
	return be_roster->FindApp(kRadLauncher, &ref) == B_OK;
}


// whether RadLauncher has a key of its own entry, which is how it looks when it took ours
static bool
RadLauncherHasKeys()
{
	BMessage settings, spec;
	ReadSettings(settings);
	for (int32 i = 0; settings.FindMessage("spec", i, &spec) == B_OK; i++) {
		if (BString(spec.GetString("command", "")).EndsWith("RadLauncher --ring"))
			return true;
	}
	return false;
}


ShortcutWindow::ShortcutWindow()
	:
	BWindow(BRect(0, 0, 100, 100), B_TRANSLATE("Launcher shortcut"),
		B_FLOATING_WINDOW_LOOK, B_NORMAL_WINDOW_FEEL,
		B_AUTO_UPDATE_SIZE_LIMITS | B_NOT_ZOOMABLE | B_CLOSE_ON_ESCAPE)
{
	fCurrent = new BStringView("current", "");
	fCurrent->SetExplicitMinSize(BSize(be_plain_font->Size() * 28, B_SIZE_UNSET));
	fCurrent->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));

	BLayoutBuilder::Group<>(this, B_VERTICAL)
		.SetInsets(B_USE_WINDOW_INSETS)
		.Add(new BStringView("ask",
			B_TRANSLATE("Press the keys that should open the launcher.")))
		.AddGroup(B_HORIZONTAL)
			.Add(fCurrent)
			.Add(new BButton(B_TRANSLATE("Clear"), new BMessage(kClear)))
		.End()
		.AddStrut(B_USE_DEFAULT_SPACING);
	BGroupLayout* layout = (BGroupLayout*)GetLayout();
	if (RadLauncherInstalled()) {
		layout->AddView(new BStringView("also", B_TRANSLATE("RadLauncher shows these apps as "
			"a pool too, and can use this key.")));
		layout->AddView(new BStringView("taken", B_TRANSLATE("If it takes the key, press new "
			"keys here to give App Factory its own.")));
	} else {
		layout->AddView(new BStringView("more", B_TRANSLATE("For pools of apps, terminal "
			"sessions, scripts and more, there is RadLauncher:")));
		layout->AddView(new LinkView("github.com/ojdorson/radlauncher",
			"https://github.com/ojdorson/radlauncher"));
	}

	_Show();
	CenterOnScreen();
}


// here, so that combinations with Command aren't taken as window shortcuts
void
ShortcutWindow::DispatchMessage(BMessage* message, BHandler* handler)
{
	int32 key;
	if ((message->what == B_KEY_DOWN || message->what == B_UNMAPPED_KEY_DOWN)
		&& message->FindInt32("key", &key) == B_OK) {
		uint32 held = 0;
		for (int32 i = 0; i < kModifierCount; i++)
			held |= message->GetInt32("modifiers", 0) & kModifiers[i];
		// on its own, a key used for typing or editing would be lost to every program
		const char* bytes = message->GetString("bytes", "");
		uint8 byte = bytes[0];
		bool typing = byte >= 0x20 || byte == B_ENTER || byte == B_TAB || byte == B_BACKSPACE
			|| (byte >= B_LEFT_ARROW && byte <= B_DOWN_ARROW);
		if (byte != B_ESCAPE) {
			if (typing && (held & ~(uint32)B_SHIFT_KEY) == 0) {
				_Show(B_TRANSLATE("That key needs Ctrl, Alt or Win with it."));
				return;
			}
			status_t status = SetKeys(key, held);
			_Show(status == B_OK ? NULL : status == B_NAME_IN_USE
				? B_TRANSLATE("Another shortcut already uses those keys.")
				: B_TRANSLATE("The shortcut could not be saved."));
			return;
		}
	}
	BWindow::DispatchMessage(message, handler);
}


void
ShortcutWindow::MessageReceived(BMessage* message)
{
	if (message->what == kClear) {
		SetKeys(-1, 0);
		_Show();
	} else
		BWindow::MessageReceived(message);
}


void
ShortcutWindow::_Show(const char* problem)
{
	BString text(B_TRANSLATE("Shortcut: %keys%"));
	text.ReplaceFirst("%keys%", CurrentKeys());
	if (problem == NULL && CurrentKeys() == B_TRANSLATE("None") && RadLauncherHasKeys())
		problem = B_TRANSLATE("RadLauncher has this key. Press new keys.");
	fCurrent->SetText(problem != NULL ? problem : text.String());
}
