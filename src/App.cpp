#include <AboutWindow.h>
#include <Alert.h>
#include <Application.h>
#include <Catalog.h>
#include <image.h>

#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "Icon.h"
#include "MainWindow.h"
#include "Tray.h"
#include "Handover.h"
#include "Launcher.h"
#include "Ring.h"

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "App"


class App : public BApplication {
public:
	App()
		:
		BApplication("application/x-vnd.OJDorson-AppFactory"),
		fWindow(NULL),
		fLaunched(false),
		fLauncherOpen(false)
	{
	}

	// launchers run "AppFactory --launch <id>"
	virtual void ArgvReceived(int32 argc, char** argv)
	{
		BString line("started:");
		for (int32 i = 1; i < argc; i++)
			line << " [" << argv[i] << "]";
		LaunchLog("%s", line.String());
		if (argc == 2 && strcmp(argv[1], "--untray") == 0) {
			fLaunched = true;
			TrayShow(false);
			return;
		}
		if (argc == 2 && (strcmp(argv[1], "--menu") == 0 || strcmp(argv[1], "--ring") == 0)) {
			fLaunched = true;
			// RadLauncher takes over the keys when it is installed
			if (HandoverEnabled() && RadLauncherInstalled()) {
				const char* arguments[] = { "--ring" };
				be_roster->Launch(kRadLauncher, 1, arguments);
				LaunchLog("handed over to RadLauncher");
				if (CountWindows() == 0 && !fLauncherOpen)
					PostMessage(B_QUIT_REQUESTED);
				return;
			}
			// one at a time; it closes itself when it loses focus
			if (!fLauncherOpen) {
				fLauncherOpen = true;
				if (strcmp(argv[1], "--ring") == 0)
					(new RingWindow())->Show();
				else
					(new LauncherWindow())->Show();
			}
			return;
		}
		if ((argc == 3 || argc == 4) && strcmp(argv[1], "--create") == 0) {
			fLaunched = true;
			_Create(argv[2], argc == 4 ? argv[3] : "");
			return;
		}
		if (argc != 3)
			return;
		bool systemBrowser = strcmp(argv[1], "--open-default") == 0;
		if (systemBrowser || strcmp(argv[1], "--open") == 0) {
			fLaunched = true;
			_OpenLink(argv[2], systemBrowser);
			return;
		}
		if (strcmp(argv[1], "--launch") != 0)
			return;
		fLaunched = true;
		_Launch(argv[2]);
	}

	virtual void ReadyToRun()
	{
		if (fLauncherOpen)
			return;
		if (fLaunched)
			PostMessage(B_QUIT_REQUESTED);
		else
			_ShowWindow();
	}

	virtual void AboutRequested()
	{
		BAboutWindow* about = new BAboutWindow(B_TRANSLATE_SYSTEM_NAME("App Factory"),
			"application/x-vnd.OJDorson-AppFactory");
		about->AddDescription(B_TRANSLATE("Turns web sites into apps of their own, running "
			"on Firefox."));
		about->AddExtraInfo(B_TRANSLATE("Contact: development@thedorsons.com\n"
			"The icon is built from Haiku's Expander and MediaConverter artwork (MIT)."));
		about->Show();
	}

	// opened again while running
	virtual void MessageReceived(BMessage* message)
	{
		if (message->what == B_SILENT_RELAUNCH)
			_ShowWindow();
		else if (message->what == kMsgLauncherClosed)
			_LauncherClosed(message);
		else if (message->what == 'rlod' && fWindow != NULL)
			fWindow->PostMessage(message);
		else
			BApplication::MessageReceived(message);
	}

private:
	void _Launch(const char* id)
	{
		Site site;
		if (!Site::Load(id, site))
			return;
		status_t status = site.Launch();
		if (status != B_OK) {
			BString text(B_TRANSLATE("%app% could not be started: %error%"));
			text.ReplaceFirst("%app%", site.name);
			text.ReplaceFirst("%error%", strerror(status));
			(new BAlert("error", text, B_TRANSLATE("OK")))->Go();
		}
	}

	// AppFactory --create <address> [name]
	void _Create(const char* url, const char* name)
	{
		if (strncmp(url, "http://", 7) != 0 && strncmp(url, "https://", 8) != 0) {
			fprintf(stderr, "AppFactory: %s is not a web address\n", url);
			return;
		}
		Site site = Site::Create();
		site.url = url;
		BString title;
		FetchIcon(url, site.IconPath(), title);
		title.ReplaceAll('/', '-');
		title.TruncateChars(40);
		title.Trim();
		if (name[0] != '\0')
			site.name = Site::FreeName(name);
		else if (!title.IsEmpty() && !Site::ReservedName(title))
			site.name = Site::FreeName(title);
		site.Save();
		site.UpdateLaunchers();
		if (fWindow != NULL) {
			BMessage created('ncrt');
			created.AddString("id", site.id);
			fWindow->PostMessage(&created);
		}
		printf("%s\n", site.name.String());
	}

	void _LauncherClosed(BMessage* message)
	{
		fLauncherOpen = false;
		const char* id;
		if (message->FindString("id", &id) == B_OK)
			_Launch(id);
		if (message->GetBool("factory", false))
			_ShowWindow();
		else if (fWindow == NULL)
			PostMessage(B_QUIT_REQUESTED);
	}

	// a link an app sent out
	void _OpenLink(const char* link, bool systemBrowser)
	{
		if (strncmp(link, "http://", 7) != 0 && strncmp(link, "https://", 8) != 0)
			return;
		Site site;
		if (Site::FindFor(link, site) && site.Launch(link) == B_OK)
			return;
		const char* args[] = { systemBrowser
			? "/bin/open" : "/boot/system/apps/Firefox/Firefox", link, NULL };
		thread_id team = load_image(2, args, (const char**)environ);
		if (team >= 0)
			resume_thread(team);
	}

	void _ShowWindow()
	{
		if (fWindow == NULL) {
			fWindow = new MainWindow();
			fWindow->Show();
		} else
			fWindow->Activate();
	}

	MainWindow*	fWindow;
	bool		fLaunched;
	bool		fLauncherOpen;
};


int
main()
{
	App().Run();
	return 0;
}
