NAME = AppFactory
TYPE = APP
APP_MIME_SIG = application/x-vnd.OJDorson-AppFactory

SRCS = src/App.cpp src/Site.cpp src/Icon.cpp src/Login.cpp src/MainWindow.cpp src/Addons.cpp src/AddonsWindow.cpp src/KeepWindow.cpp src/Tray.cpp src/Shortcut.cpp src/Preferences.cpp src/Ring.cpp shared/updater/Updates.cpp shared/updater/Updater.cpp
LOCAL_INCLUDE_PATHS = shared shared/updater
RDEFS = AppFactory.rdef
LIBS = be tracker translation localestub shared $(STDCPPLIBS)

WARNINGS = ALL
LOCALES = en
SYSTEM_INCLUDE_PATHS = /boot/system/develop/headers/private/interface
OPTIMIZE := FULL

DEVEL_DIRECTORY := $(shell findpaths -r "makefile_engine" B_FIND_PATH_DEVELOP_DIRECTORY)
include $(DEVEL_DIRECTORY)/etc/makefile-engine

default: $(OBJ_DIR)/libfactoryshim.so

$(OBJ_DIR)/libfactoryshim.so: src/shim.cpp
	$(CXX) -shared -fPIC -O2 -Wall -o $@ $<
