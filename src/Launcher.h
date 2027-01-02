#ifndef LAUNCHER_H
#define LAUNCHER_H


#include <SupportDefs.h>


// sent to the application as it closes, with "id" for an app, "factory" for the
// main window, or neither
const uint32 kMsgLauncherClosed = 'lcls';


#endif	// LAUNCHER_H
