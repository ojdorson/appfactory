#include "Site.h"

#include <AppFileInfo.h>
#include <Application.h>
#include <Catalog.h>
#include <Directory.h>
#include <Entry.h>
#include <File.h>
#include <FindDirectory.h>
#include <Message.h>
#include <Mime.h>
#include <Roster.h>
#include <StringList.h>

#include <image.h>

#include <algorithm>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/stat.h>
#include <unistd.h>

#include "Icon.h"

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "Site"


static const char* kFirefox = "/boot/system/apps/Firefox";


static BPath
UserPath(directory_which which, const char* leaf)
{
	BPath path;
	find_directory(which, &path, true);
	path.Append(leaf);
	return path;
}


void
LaunchLog(const char* format, ...)
{
	BPath path = UserPath(B_USER_LOG_DIRECTORY, "AppFactory.log");
	struct stat info;
	// one older log is kept
	if (stat(path.Path(), &info) == 0 && info.st_size > 256 * 1024) {
		BString old(path.Path());
		old << ".old";
		rename(path.Path(), old.String());
	}
	FILE* file = fopen(path.Path(), "a");
	if (file == NULL)
		return;
	char stamp[32];
	time_t now = time(NULL);
	strftime(stamp, sizeof(stamp), "%Y-%m-%d %H:%M:%S", localtime(&now));
	fprintf(file, "%s [%d] ", stamp, (int)getpid());
	va_list arguments;
	va_start(arguments, format);
	vfprintf(file, format, arguments);
	va_end(arguments);
	fputc('\n', file);
	fclose(file);
}


status_t
ReadFile(const char* path, BString& data)
{
	BFile file(path, B_READ_ONLY);
	off_t size;
	status_t status = file.GetSize(&size);
	if (status != B_OK)
		return status;

	char* buffer = data.LockBuffer(size);
	ssize_t read = file.Read(buffer, size);
	data.UnlockBuffer(read < 0 ? 0 : read);
	return read == size ? B_OK : B_IO_ERROR;
}


status_t
WriteFile(const char* path, const void* data, size_t size)
{
	BFile file(path, B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
	status_t status = file.InitCheck();
	if (status != B_OK)
		return status;
	return file.Write(data, size) == (ssize_t)size ? B_OK : B_IO_ERROR;
}


static status_t
WriteFile(const BPath& path, const BString& data)
{
	return WriteFile(path.Path(), data.String(), data.Length());
}


static const char* kGroupName = "AppFactory";
static const char* kOldGroupName = "Web apps";


static BPath
GroupMarker()
{
	BPath path = UserPath(B_USER_SETTINGS_DIRECTORY, "AppFactory");
	create_directory(path.Path(), 0755);
	path.Append("grouped");
	return path;
}


// these already mean something where the launchers go
bool
Site::ReservedName(const BString& name)
{
	return name == "." || name == ".." || name.ICompare(kGroupName) == 0;
}


// each app needs a name of its own for its launcher
BString
Site::FreeName(const BString& base)
{
	std::vector<Site> sites = LoadAll();
	BString name(base);
	for (int32 i = 2; std::any_of(sites.begin(), sites.end(),
			[&name](const Site& other) { return other.name.ICompare(name) == 0; }); i++) {
		name = base;
		name << " " << i;
	}
	return name;
}


// not yet named by the user
bool
Site::IsDefaultName(const BString& name)
{
	BString base(B_TRANSLATE("New app"));
	if (!name.StartsWith(base))
		return false;
	for (int32 i = base.Length(); i < name.Length(); i++) {
		if (name[i] != ' ' && (name[i] < '0' || name[i] > '9'))
			return false;
	}
	return true;
}


bool
Site::Grouped()
{
	return BEntry(GroupMarker().Path()).Exists();
}


// the folder used to be called "Web apps"
void
Site::RenameOldGroup()
{
	BPath menu = UserPath(B_USER_DESKBAR_DIRECTORY, "Applications");
	BEntry old(BPath(menu.Path(), kOldGroupName).Path());
	if (Grouped() && old.IsDirectory() && !BEntry(BPath(menu.Path(), kGroupName).Path()).Exists())
		old.Rename(BPath(menu.Path(), kGroupName).Path());
}


void
Site::SetGrouped(bool grouped)
{
	BPath menu = UserPath(B_USER_DESKBAR_DIRECTORY, "Applications");
	BPath group(menu.Path(), kGroupName);
	if (grouped) {
		WriteFile(GroupMarker().Path(), "", 0);
		create_directory(group.Path(), 0755);
	} else
		unlink(GroupMarker().Path());

	for (const Site& site : LoadAll()) {
		BEntry link(BPath(grouped ? menu.Path() : group.Path(), site.name).Path());
		BPath to(grouped ? group.Path() : menu.Path(), site.name);
		if (link.IsSymLink())
			link.Rename(to.Path());
	}
	// stays if something else was put in it
	if (!grouped)
		rmdir(group.Path());
}


std::vector<Site>
Site::LoadAll()
{
	std::vector<Site> sites;
	BDirectory directory(UserPath(B_USER_SETTINGS_DIRECTORY, "AppFactory").Path());
	BEntry entry;
	while (directory.GetNextEntry(&entry) == B_OK) {
		Site site;
		if (Load(entry.Name(), site))
			sites.push_back(site);
	}
	return sites;
}


bool
Site::Load(const char* id, Site& site)
{
	site.id = id;
	BPath path = site.Folder();
	path.Append("settings");

	BFile file(path.Path(), B_READ_ONLY);
	BMessage message;
	if (file.InitCheck() != B_OK || message.Unflatten(&file) != B_OK)
		return false;

	site.name = message.GetString("name", "");
	site.url = message.GetString("url", "");
	site.keep = message.GetString("keep", "");
	site.links = message.GetInt32("links", LINKS_FIREFOX);
	site.tabs = message.GetBool("tabs", false);
	site.toolbar = message.GetBool("toolbar", false);
	site.deskbar = message.GetBool("deskbar", true);

	site.addons.clear();
	Addon addon;
	for (int32 i = 0; message.FindString("addon_id", i, &addon.id) == B_OK; i++) {
		addon.name = message.GetString("addon_name", i, "");
		addon.url = message.GetString("addon_url", i, "");
		site.addons.push_back(addon);
	}
	site.removed.MakeEmpty();
	BString id_;
	for (int32 i = 0; message.FindString("removed", i, &id_) == B_OK; i++)
		site.removed.Add(id_);
	return true;
}


static BPath
DefaultsPath()
{
	BPath path = UserPath(B_USER_SETTINGS_DIRECTORY, "AppFactory");
	create_directory(path.Path(), 0755);
	path.Append("defaults");
	return path;
}


Site
Site::Defaults()
{
	Site site;
	BFile file(DefaultsPath().Path(), B_READ_ONLY);
	BMessage message;
	if (file.InitCheck() == B_OK && message.Unflatten(&file) == B_OK) {
		site.links = message.GetInt32("links", site.links);
		site.tabs = message.GetBool("tabs", site.tabs);
		site.toolbar = message.GetBool("toolbar", site.toolbar);
		site.deskbar = message.GetBool("deskbar", site.deskbar);
	}
	return site;
}


void
Site::SetDefaults(const Site& site)
{
	BMessage message;
	message.AddInt32("links", site.links);
	message.AddBool("tabs", site.tabs);
	message.AddBool("toolbar", site.toolbar);
	message.AddBool("deskbar", site.deskbar);
	BFile file(DefaultsPath().Path(), B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
	if (file.InitCheck() == B_OK)
		message.Flatten(&file);
}


Site
Site::Create()
{
	Site site = Defaults();
	srand(system_time());
	do {
		site.id = "";
		for (int i = 0; i < 5; i++)
			site.id << (char)('a' + rand() % 26);
	} while (BEntry(site.Folder().Path()).Exists());

	site.name = FreeName(B_TRANSLATE("New app"));
	site.Save();
	return site;
}


status_t
Site::Save() const
{
	create_directory(Folder().Path(), 0755);
	BPath path = Folder();
	path.Append("settings");

	BMessage message;
	message.AddString("name", name);
	message.AddString("url", url);
	message.AddString("keep", keep);
	message.AddInt32("links", links);
	message.AddBool("tabs", tabs);
	message.AddBool("toolbar", toolbar);
	message.AddBool("deskbar", deskbar);

	for (const Addon& addon : addons) {
		message.AddString("addon_id", addon.id);
		message.AddString("addon_name", addon.name);
		message.AddString("addon_url", addon.url);
	}
	for (int32 i = 0; i < removed.CountStrings(); i++)
		message.AddString("removed", removed.StringAt(i));

	BFile file(path.Path(), B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
	status_t status = file.InitCheck();
	return status != B_OK ? status : message.Flatten(&file);
}


static void
RemoveTree(const char* path)
{
	BEntry entry(path);
	if (entry.IsDirectory()) {
		BDirectory directory(path);
		BEntry child;
		while (directory.GetNextEntry(&child) == B_OK) {
			BPath childPath(&child);
			RemoveTree(childPath.Path());
		}
	}
	entry.Remove();
}


// The engine can be rebuilt; the settings folder holds logins, so it goes to the Trash.
void
Site::Remove()
{
	Site gone = *this;
	gone.deskbar = false;
	gone.url = "";
	gone.UpdateLaunchers();

	BString engine("AppFactory/");
	engine << id;
	RemoveTree(UserPath(B_USER_NONPACKAGED_DATA_DIRECTORY, engine).Path());

	BPath trash;
	find_directory(B_TRASH_DIRECTORY, &trash, true);
	BDirectory trashDirectory(trash.Path());
	BString trashName(name);
	trashName << " (App Factory " << id << ")";
	BEntry(Folder().Path()).MoveTo(&trashDirectory, trashName);
}


bool
Site::IsComplete() const
{
	return !name.IsEmpty() && name.FindFirst('/') < 0
		&& (url.StartsWith("http://") || url.StartsWith("https://"));
}


bool
Site::IsRunning() const
{
	return be_roster->IsRunning(Signature().String());
}


BString
Site::Host() const
{
	BString host(url);
	host.Remove(0, host.FindFirst("//") + 2);
	int32 end = host.FindFirst('/');
	if (end >= 0)
		host.Truncate(end);
	end = host.FindFirst(':');
	if (end >= 0)
		host.Truncate(end);
	host.ToLower();
	if (host.StartsWith("www."))
		host.Remove(0, 4);
	return host;
}


// the app a link belongs to, the most specific if several do
bool
Site::FindFor(const char* address, Site& site)
{
	Site link;
	link.url = address;
	BString host = link.Host();

	int32 best = 0;
	for (const Site& other : LoadAll()) {
		if (!other.IsComplete())
			continue;
		BString own = other.Host();
		if (own == "gmail.com" && host == "mail.google.com")
			own = host;
		BString parent(".");
		parent << own;
		if ((host == own || host.EndsWith(parent)) && own.Length() > best) {
			site = other;
			best = own.Length();
		}
	}
	return best > 0;
}


BString
Site::Signature() const
{
	BString signature("application/x-vnd.Mozilla-Fx");
	signature << id;
	return signature;
}


BPath
Site::Folder() const
{
	BString leaf("AppFactory/");
	leaf << id;
	return UserPath(B_USER_SETTINGS_DIRECTORY, leaf);
}


BPath
Site::IconPath() const
{
	BPath path = Folder();
	path.Append("icon");
	return path;
}


BPath
Site::LauncherPath() const
{
	BPath path = UserPath(B_USER_NONPACKAGED_DIRECTORY, "apps/AppFactory");
	create_directory(path.Path(), 0755);
	path.Append(name);
	return path;
}


void
Site::UpdateLaunchers(const char* oldName) const
{
	BPath launchers = UserPath(B_USER_NONPACKAGED_DIRECTORY, "apps/AppFactory");
	BPath menu = UserPath(B_USER_DESKBAR_DIRECTORY, "Applications");
	BPath desktopPath;
	find_directory(B_DESKTOP_DIRECTORY, &desktopPath);

	BString previous(oldName != NULL ? oldName : name.String());
	if (!previous.IsEmpty() && previous.FindFirst('/') < 0) {
		BPath old(launchers.Path(), previous);
		BString script;
		// only ever delete what carries this app's id
		BString marker;
		marker << "--launch " << id << "\n";
		if (ReadFile(old.Path(), script) == B_OK && script.FindFirst(marker) >= 0) {
			BPath group(menu.Path(), kGroupName);
			BPath links[] = { BPath(menu.Path(), previous), BPath(group.Path(), previous),
				BPath(desktopPath.Path(), previous) };
			for (const BPath& link : links) {
				char target[B_PATH_NAME_LENGTH];
				ssize_t length = readlink(link.Path(), target, sizeof(target) - 1);
				if (length > 0 && BString(target, length) == old.Path())
					unlink(link.Path());
			}
			unlink(old.Path());
		}
	}

	if (!IsComplete())
		return;

	BPath launcher = LauncherPath();
	if (BEntry(launcher.Path()).Exists())
		return;

	app_info info;
	be_app->GetAppInfo(&info);
	BPath factory(&info.ref);

	BString script;
	script << "#!/bin/sh\nexec '" << factory.Path() << "' --launch " << id << "\n";
	WriteFile(launcher, script);
	chmod(launcher.Path(), 0755);
	ApplyIcon(IconPath(), launcher.Path());

	if (Grouped())
		menu.Append(kGroupName);
	create_directory(menu.Path(), 0755);
	if (deskbar)
		symlink(launcher.Path(), BPath(menu.Path(), name).Path());
}


static void
LinkContents(const char* from, const BPath& to, const char* skip1, const char* skip2 = "",
	const char* skip3 = "")
{
	create_directory(to.Path(), 0755);
	BDirectory directory(from);
	BEntry entry;
	while (directory.GetNextEntry(&entry) == B_OK) {
		const char* leaf = entry.Name();
		if (strcmp(leaf, skip1) == 0 || strcmp(leaf, skip2) == 0 || strcmp(leaf, skip3) == 0)
			continue;
		BPath source(&entry);
		symlink(source.Path(), BPath(to.Path(), leaf).Path());
	}
}


status_t
Site::_BuildEngine(BPath& binary) const
{
	BString leaf("AppFactory/");
	leaf << id;
	BPath engine = UserPath(B_USER_NONPACKAGED_DATA_DIRECTORY, leaf);
	binary.SetTo(engine.Path(), name);

	BPath firefox(kFirefox, "Firefox");
	struct stat info;
	if (stat(firefox.Path(), &info) != 0)
		return B_ENTRY_NOT_FOUND;

	BString stamp;
	stamp << (int64)info.st_mtime << " " << name;
	BPath stampPath(engine.Path(), ".built-from");
	BString built;
	if (ReadFile(stampPath.Path(), built) == B_OK && built == stamp)
		return B_OK;

	RemoveTree(engine.Path());
	create_directory(engine.Path(), 0755);
	LinkContents(kFirefox, engine, "Firefox", "defaults");
	BPath pref(engine.Path(), "defaults/pref");
	LinkContents(BPath(kFirefox, "defaults/pref").Path(), pref, "");

	// Firefox finds its files next to the program, so this one is a real copy
	BString program;
	status_t status = ReadFile(firefox.Path(), program);
	if (status == B_OK)
		status = WriteFile(binary.Path(), program.String(), program.Length());
	if (status != B_OK)
		return status;
	chmod(binary.Path(), 0755);

	// closed before update_mime_info() reads the resources back
	{
		BFile file(binary.Path(), B_READ_WRITE);
		BAppFileInfo appInfo(&file);
		appInfo.SetSignature(Signature().String());
		appInfo.SetAppFlags(B_MULTIPLE_LAUNCH);
	}
	update_mime_info(binary.Path(), false, true, B_UPDATE_MIME_INFO_FORCE_KEEP_TYPE);
	ApplyIcon(IconPath(), binary.Path());

	return WriteFile(stampPath, stamp);
}


static BString
Quoted(const BString& string)
{
	BString quoted(string);
	quoted.CharacterEscape("\\\"", '\\');
	quoted.RemoveAll("\n");
	quoted.Prepend("\"");
	quoted << "\"";
	return quoted;
}


// Outside links are caught by Firefox's autoconfig script, in this copy only.
static const char* kScript = R"JS(
let mainBrowser = 0;
let signIns = new Set();

// Started on its own, from QuickLaunch or Tracker: it would open Firefox's own profile.
// App Factory starts the app properly, and this copy leaves.
if (!Services.env.exists("APPFACTORY_SIGNATURE")) {
	Services.obs.addObserver(function startOver() {
		Services.obs.removeObserver(startOver, "final-ui-startup");
		let process = Cc["@mozilla.org/process/util;1"].createInstance(Ci.nsIProcess);
		let shell = Cc["@mozilla.org/file/local;1"].createInstance(Ci.nsIFile);
		shell.initWithPath("/bin/sh");
		process.init(shell);
		let args = ["-c", 'exec "$1" --launch "$2"', "sh", factory, siteId];
		process.runwAsync(args, args.length);
		Services.startup.quit(Ci.nsIAppStartup.eForceQuit);
	}, "final-ui-startup");
}

// sign-in and payment pages say which app to come back to
function returnsHere(url, win) {
	let query = new win.URLSearchParams(url.query);
	if (query.has("SAMLRequest"))
		return true;
	return ["redirect_uri", "redirect_url", "return_to", "return_url", "returnTo", "returnUrl",
		"success_url", "cancel_url", "callback", "continue", "next"].some(name => {
		try {
			return inside(Services.io.newURI(query.get(name)).host);
		} catch (error) {
			return false;
		}
	});
}

// wherever the main window is redirected to belongs to the app too
function add(host) {
	keep.push(host);
	if (host == "google.com" || host.endsWith(".google.com"))
		keep.push("accounts.google.com", "googleusercontent.com");
}

keep.forEach(add);

function inside(host) {
	return keep.some(k => host == k || host.endsWith("." + k));
}

// entries with a path keep only those pages
function keptPage(url) {
	return keep.some(k => {
		let slash = k.indexOf("/");
		if (slash < 0)
			return false;
		let host = k.slice(0, slash);
		return (url.host == host || url.host.endsWith("." + host))
			&& url.filePath.startsWith(k.slice(slash));
	});
}

function handOff(url) {
	let process = Cc["@mozilla.org/process/util;1"].createInstance(Ci.nsIProcess);
	let shell = Cc["@mozilla.org/file/local;1"].createInstance(Ci.nsIFile);
	shell.initWithPath("/bin/sh");
	process.init(shell);
	// App Factory passes it to the link's own app, or else to the browser
	let args = ["-c", "unset LD_PRELOAD APPFACTORY_SIGNATURE XRE_PROFILE_PATH XRE_PROFILE_LOCAL_PATH;"
		+ ' exec "$1" "$2" "$3"', "sh", factory, links == 1 ? "--open-default" : "--open", url];
	process.runwAsync(args, args.length);
}

if (links != 2) {
	Services.obs.addObserver(subject => {
		let channel = subject.QueryInterface(Ci.nsIHttpChannel);
		let info = channel.loadInfo;
		if (info.externalContentPolicyType != Ci.nsIContentPolicy.TYPE_DOCUMENT)
			return;
		let context = info.browsingContext;
		if (!context)
			return;
		if (!mainBrowser)
			mainBrowser = context.browserId;
		if (context.browserId == mainBrowser) {
			if (!inside(channel.URI.host))
				add(channel.URI.host);
			return;
		}
		if (!context.currentWindowGlobal?.isInitialDocument)
			return;
		let win = context.topChromeWindow;
		// sized pop-ups are sign-in windows
		if (!win?.gBrowser || !win.toolbar.visible)
			return;

		let url = channel.URI;
		// Google wraps links in mail and documents
		if (/(^|\.)google\.com$/.test(url.host) && url.filePath == "/url") {
			let query = new win.URLSearchParams(url.query);
			let target = query.get("q") || query.get("url");
			if (/^https?:/.test(target))
				url = Services.io.newURI(target);
		}
		if (inside(url.host) || signIns.has(context.browserId))
			return;
		// the whole window stays, however the provider redirects it
		if (keptPage(url) || returnsHere(url, win)) {
			signIns.add(context.browserId);
			return;
		}

		channel.cancel(Cr.NS_BINDING_ABORTED);
		handOff(url.spec);
		win.setTimeout(() => {
			let tab = win.gBrowser.getTabForBrowser(context.embedderElement);
			if (win.gBrowser.tabs.length > 1 && tab)
				win.gBrowser.removeTab(tab);
			else
				win.close();
		}, 0);
	}, "http-on-modify-request");
}
)JS";


status_t
Site::_Configure(const BPath& engine) const
{
	app_info info;
	be_app->GetAppInfo(&info);
	BPath factory(&info.ref);

	BString host = Host();
	BString hosts(Quoted(host));
	BString extra(keep);
	extra.ReplaceAll(",", " ");
	BStringList list;
	extra.Split(" ", true, list);
	for (int32 i = 0; i < list.CountStrings(); i++)
		hosts << ", " << Quoted(list.StringAt(i));

	BString config("// App Factory\n");
	config << "const keep = [" << hosts << "];\nconst links = " << links
		<< ";\nconst factory = " << Quoted(factory.Path()) << ";\nconst siteId = " << Quoted(id)
		<< ";\n" << kScript;

	status_t status = WriteFile(BPath(engine.Path(), "factory.cfg"), config);
	if (status == B_OK) {
		status = WriteFile(BPath(engine.Path(), "defaults/pref/autoconfig.js"),
			"// App Factory\n"
			"pref(\"general.config.filename\", \"factory.cfg\");\n"
			"pref(\"general.config.obscure_value\", 0);\n"
			"pref(\"general.config.sandbox_enabled\", false);\n");
	}

	// Firefox installs and removes add-ons from its policy file
	BString policy;
	for (const Addon& addon : addons) {
		policy << (policy.IsEmpty() ? "" : ",\n") << Quoted(addon.id)
			<< ": {\"installation_mode\": \"normal_installed\", \"install_url\": "
			<< Quoted(addon.url) << "}";
	}
	for (int32 i = 0; i < removed.CountStrings(); i++) {
		policy << (policy.IsEmpty() ? "" : ",\n") << Quoted(removed.StringAt(i))
			<< ": {\"installation_mode\": \"blocked\"}";
	}
	BPath distribution(engine.Path(), "distribution");
	create_directory(distribution.Path(), 0755);
	BPath policies(distribution.Path(), "policies.json");
	if (policy.IsEmpty())
		unlink(policies.Path());
	else {
		policy.Prepend("{\"policies\": {\"ExtensionSettings\": {\n");
		policy << "\n}}}\n";
		if (status == B_OK)
			status = WriteFile(policies, policy);
	}
	return status;
}


// A link goes to the app if it is running: Firefox hands it over by itself.
status_t
Site::Launch(const char* link) const
{
	bool running = IsRunning();
	LaunchLog("launch %s (%s) link=%s running=%d", id.String(), name.String(),
		link != NULL ? link : "-", running);
	if (running && link == NULL) {
		team_id team = be_roster->TeamFor(Signature().String());
		LaunchLog("  already running, team %d, activating", (int)team);
		return be_roster->ActivateApp(team);
	}
	if (!IsComplete())
		return B_BAD_VALUE;

	BString leaf("AppFactory/");
	leaf << id;
	BPath binary(UserPath(B_USER_NONPACKAGED_DATA_DIRECTORY, leaf).Path(), name);
	status_t status = B_OK;
	if (!running) {
		status = _BuildEngine(binary);
		if (status != B_OK)
			return status;
		BPath engine;
		binary.GetParent(&engine);
		status = _Configure(engine);
		if (status != B_OK)
			return status;
	}

	BString profilePath;
	profilePath << Folder().Path() << "/profile";
	if (!running) {
		BPath chrome(profilePath, "chrome");
		create_directory(chrome.Path(), 0755);
		BString preferences;
		preferences << "user_pref(\"browser.link.open_newwindow\", " << (tabs ? 3 : 2) << ");\n"
			"user_pref(\"toolkit.legacyUserProfileCustomizations.stylesheets\", true);\n"
			"user_pref(\"browser.shell.checkDefaultBrowser\", false);\n"
			"user_pref(\"browser.cache.disk.smart_size.enabled\", false);\n"
			"user_pref(\"browser.cache.disk.capacity\", 256000);\n"
			"user_pref(\"browser.aboutwelcome.enabled\", false);\n"
			"user_pref(\"browser.startup.couldRestoreSession.count\", 2);\n"
			"user_pref(\"trailhead.firstrun.didSeeAboutWelcome\", true);\n"
			"user_pref(\"datareporting.policy.dataSubmissionPolicyBypassNotification\", true);\n";
		WriteFile(BPath(profilePath.String(), "user.js"), preferences);

		// the tab strip only appears once there is a second tab
		BString style(tabs
			? "#TabsToolbar:not(:has(.tabbrowser-tab ~ .tabbrowser-tab))"
			: "#TabsToolbar");
		if (!toolbar)
			style << ", #nav-bar, #PersonalToolbar, #toolbar-menubar";
		style << " {\n\tvisibility: collapse !important;\n}\n";
		WriteFile(BPath(chrome.Path(), "userChrome.css"), style);
	}

	app_info factory;
	be_app->GetAppInfo(&factory);
	BPath shim(&factory.ref);
	shim.GetParent(&shim);
	shim.Append("libfactoryshim.so");
	if (!BEntry(shim.Path()).Exists())
		return B_ENTRY_NOT_FOUND;

	BString preload("LD_PRELOAD=");
	preload << shim.Path();
	BString signature("APPFACTORY_SIGNATURE=");
	signature << Signature();
	std::vector<const char*> environment;
	for (char** variable = environ; *variable != NULL; variable++)
		environment.push_back(*variable);
	environment.push_back(preload.String());
	environment.push_back(signature.String());
	environment.push_back(NULL);

	std::vector<const char*> args = { binary.Path(), "--profile", profilePath.String() };
	if (!running)
		args.push_back("--new-instance");
	args.push_back(link != NULL ? link : url.String());
	args.push_back(NULL);
	BString line("  start:");
	for (size_t i = 0; i + 1 < args.size(); i++)
		line << " [" << args[i] << "]";
	LaunchLog("%s", line.String());
	LaunchLog("  signature %s, inherited XRE_PROFILE_PATH=%s XRE_PROFILE_LOCAL_PATH=%s",
		Signature().String(), getenv("XRE_PROFILE_PATH") != NULL ? getenv("XRE_PROFILE_PATH") : "-",
		getenv("XRE_PROFILE_LOCAL_PATH") != NULL ? getenv("XRE_PROFILE_LOCAL_PATH") : "-");
	thread_id team = load_image(args.size() - 1, args.data(), environment.data());
	LaunchLog("  load_image: %d", (int)team);
	if (team < 0)
		return team;
	return resume_thread(team);
}
