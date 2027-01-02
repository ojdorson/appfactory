#ifndef UPDATES_H
#define UPDATES_H


#include <String.h>
#include <SupportDefs.h>


// Whether a release tag ("v1.0", "v1.0-5", "v1.1-beta2") is newer than the running version
// ("1.0-4"). A number after a dash is a revision; alpha, beta and rc come before the release.
bool IsNewerVersion(const char* tag, const char* running);

// Asks GitHub for the releases of a repository ("owner/name"; pre-releases count) and says
// whether one is newer than the running version. Blocks on the network, so call it from a
// thread of its own.
status_t CheckForUpdate(const char* repository, const char* agent, const char* running,
	BString& tag, BString& url, bool& newer);


#endif	// UPDATES_H
