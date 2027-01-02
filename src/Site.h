#ifndef SITE_H
#define SITE_H

#include <Path.h>
#include <String.h>
#include <StringList.h>

#include <vector>


enum {
	LINKS_FIREFOX,
	LINKS_DEFAULT,
	LINKS_STAY
};


struct Addon {
	BString	id;
	BString	name;
	BString	url;
};


struct Site {
	BString	id;
	BString	name;
	BString	url;
	BString	keep;
	std::vector<Addon> addons;
	BStringList removed;
	int32	links = LINKS_FIREFOX;
	bool	tabs = false;
	bool	toolbar = false;
	bool	deskbar = true;

	static	std::vector<Site>	LoadAll();
	// whether the Deskbar entries go in a submenu of their own
	static	bool				ReservedName(const BString& name);
	// "base", numbered if another app has it
	static	BString				FreeName(const BString& base);
	static	bool				IsDefaultName(const BString& name);
	static	bool				Grouped();
	static	void				SetGrouped(bool grouped);
	static	void				RenameOldGroup();
	static	bool				Load(const char* id, Site& site);
	static	Site				Create();
	// what a new app starts with
	static	Site				Defaults();
	static	void				SetDefaults(const Site& site);

			status_t			Save() const;
			void				Remove();
			bool				IsComplete() const;
			bool				IsRunning() const;
			BString				Signature() const;
			BPath				Folder() const;
			BPath				IconPath() const;
			BPath				LauncherPath() const;

			void				UpdateLaunchers(const char* oldName = NULL) const;
			status_t			Launch(const char* link = NULL) const;
	static	bool				FindFor(const char* address, Site& site);
			BString				Host() const;

private:
			status_t			_BuildEngine(BPath& binary) const;
			status_t			_Configure(const BPath& engine) const;
};


status_t	ReadFile(const char* path, BString& data);
status_t	WriteFile(const char* path, const void* data, size_t size);

// one line in ~/config/var/log/AppFactory.log, for finding out how an app got started
void		LaunchLog(const char* format, ...) __attribute__((format(printf, 1, 2)));


#endif	// SITE_H
