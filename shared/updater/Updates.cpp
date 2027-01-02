#include "Updates.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>


namespace {

struct Version {
	int	numbers[3] = { 0, 0, 0 };
	int	stage = 3;
	int	stageNumber = 0;
	int	revision = 0;
};


Version
ParseVersion(const char* text)
{
	Version version;
	if (*text == 'v' || *text == 'V')
		text++;
	for (int i = 0; i < 3; i++) {
		version.numbers[i] = atoi(text);
		while (*text >= '0' && *text <= '9')
			text++;
		if (*text != '.')
			break;
		text++;
	}
	while (*text != '\0' && *text != '-' && *text != '~')
		text++;
	if (*text == '\0')
		return version;
	text++;
	if (strncmp(text, "alpha", 5) == 0) {
		version.stage = 0;
		version.stageNumber = atoi(text + 5);
	} else if (strncmp(text, "beta", 4) == 0) {
		version.stage = 1;
		version.stageNumber = atoi(text + 4);
	} else if (strncmp(text, "rc", 2) == 0) {
		version.stage = 2;
		version.stageNumber = atoi(text + 2);
	} else
		version.revision = atoi(text);
	return version;
}


bool
IsNewer(const Version& a, const Version& b)
{
	for (int i = 0; i < 3; i++) {
		if (a.numbers[i] != b.numbers[i])
			return a.numbers[i] > b.numbers[i];
	}
	if (a.stage != b.stage)
		return a.stage > b.stage;
	if (a.stageNumber != b.stageNumber)
		return a.stageNumber > b.stageNumber;
	return a.revision > b.revision;
}

}	// namespace


bool
IsNewerVersion(const char* tag, const char* running)
{
	return IsNewer(ParseVersion(tag), ParseVersion(running));
}


status_t
CheckForUpdate(const char* repository, const char* agent, const char* running, BString& tag,
	BString& url, bool& newer)
{
	BString command;
	command << "curl --silent --location --max-time 20 --user-agent '" << agent
		<< "' --header 'Accept: application/vnd.github+json' "
		<< "'https://api.github.com/repos/" << repository << "/releases?per_page=20' 2>/dev/null";
	FILE* pipe = popen(command.String(), "r");
	if (pipe == NULL)
		return B_ERROR;
	BString body;
	char buffer[4096];
	size_t size;
	while ((size = fread(buffer, 1, sizeof(buffer), pipe)) > 0)
		body.Append(buffer, size);
	if (pclose(pipe) != 0 || body.IsEmpty())
		return B_ERROR;
	// an error answer is an object with a message; the list of releases is an array
	body.Trim();
	if (body.ByteAt(0) != '[')
		return B_ERROR;

	Version best = ParseVersion(running);
	newer = false;
	int32 at = 0;
	while ((at = body.FindFirst("\"tag_name\"", at)) >= 0) {
		at += 10;
		int32 start = body.FindFirst('"', body.FindFirst(':', at) + 1);
		if (start < 0)
			break;
		int32 end = body.FindFirst('"', start + 1);
		if (end < 0)
			break;
		BString name;
		body.CopyInto(name, start + 1, end - start - 1);
		at = end;
		Version candidate = ParseVersion(name.String());
		if (IsNewer(candidate, best)) {
			best = candidate;
			tag = name;
			newer = true;
		}
	}
	if (newer) {
		url = "https://github.com/";
		url << repository << "/releases/tag/" << tag;
	}
	return B_OK;
}
