# AppFactory user guide

AppFactory turns a web site into an app of its own on Haiku, with its own name, icon,
logins and settings. The apps run on the Firefox you have installed.

![AppFactory's main window](screenshots/main-window.png)

## Quick start

1. Click **+** under the list.
2. Type the site's **URL**. The name is taken from the site; type a **Name** to use your own.
3. Click **From site** to use the site's icon, or **Choose…** for a file's icon or a picture.
   **From site** takes the largest icon the site offers, including the ones in its web app
   manifest, and uses Google's own icons for Calendar, Drive, Docs, Sheets, Slides, Forms,
   Gmail, Meet, Keep, Chat and Sites.
   You can also drag one onto the icon box.
4. Click **Open**, or double-click it in the list.

Changes take effect right away. An app that is already running picks most of them up the
next time you quit and open it.

The **Website** menu has the same actions, with **Alt+N** for **New** and
**Alt+O** for **Open**.

![The OpenStreetMap app](screenshots/app-window.png)

## Opening your apps

New apps are listed with your other applications; untick **Add to Deskbar's Applications menu** to
leave one out. **Group the apps in a Deskbar folder** in **Preferences** (**App** menu) keeps them together
in an **AppFactory** submenu there.

**Show AppFactory in the Deskbar tray** in **Preferences** adds one AppFactory icon to the Deskbar
tray. Click it for a menu of all your apps; **AppFactory…** opens the main window and
**Remove from Deskbar** takes the icon away.

![The tray menu](screenshots/tray-menu.png)

**Preferences** also has the launcher shortcut (**Change…**). It sets keys that open a launcher at the
mouse pointer, from anywhere: your apps as icons around the pointer (see The ring, below).

A key that types or edits needs Ctrl, Alt or Win with it. Keys such as F1 to F12, Home,
End or a media key work on their own. A key another shortcut already uses never reaches
AppFactory, so nothing happens when you press it. **Clear** removes yours.

The shortcut is an ordinary entry in Haiku's **Shortcuts** preferences, running
`AppFactory --ring`, so you can change it there too. Close Shortcuts first if you set it
in AppFactory.

[RadLauncher](https://github.com/ojdorson/radlauncher) is a fuller launcher with the same look:
pools of apps, folders, terminal sessions and scripts, each with its own key. It shows your App
Factory apps as a pool of their own, and can use the same key. If it takes the key, the window
shows that RadLauncher has it, and pressing new keys there gives AppFactory a key of its own.

### The ring

`AppFactory --ring` opens the apps as icons around the mouse pointer, on a dark panel: eight
in the first ring, sixteen in the next, with the middle left empty for the pointer.
Click an icon to open its app, or press **1** to **9** to open one of the first nine.
Type part of a name and the other icons dim while the first match is highlighted and tinted;
Backspace corrects it and Enter opens the highlighted app. The arrow keys move the
highlight. Drag an app onto another place to put it where you want it; the places are kept.
Esc closes the ring.

![The ring](screenshots/ring.png)

AppFactory doesn't need to be running for your apps to work. It does need to stay where
you installed it.

## New apps

**New apps** in **Preferences** sets the link and toolbar options and the Deskbar
entry that a new app starts with. Apps you have already made keep their own.

From a terminal, `AppFactory --create <address> [name]` makes an app without the window, with
the site's icon and name unless you give a name. An open AppFactory window shows it in the list.

## Links

**Same-site links open in** a new window or a new tab, when the site asks for one.

**Links out of the app** says where a new window for another site goes: Firefox, your
preferred browser, or the app itself. A link to a site you have made an app for opens in
that app instead.

Links that replace the page you are on stay in the app.

**Show toolbar** gives the app Firefox's address bar and buttons.

## Signing in

Sign in as you would in a browser. Each app keeps its own logins, apart from Firefox and
from your other apps.

**Use existing Firefox login…** copies the saved passwords and cookies for the site, and for
its kept sites, from Firefox. Nothing else is copied. Quit the app first.

## In-app sites

Sign-in and payment pages that lead back to the app stay in it. If one is sent to your
browser anyway, click **In-app sites…** and tick the sign-in provider, or type the address
under **Other site**.

![In-app sites](screenshots/kept-sites.png)

## Add-ons

Click **Use add-ons…** and tick the ones you want from your Firefox. To add another, enter
its URL from addons.mozilla.org and click **Add**; the window has a link to the site.
Add-ons are installed the next time the app starts.

![Add-ons](screenshots/add-ons.png)

## Removing an app

Select it and click **−** under the list. Quit the app first. Its logins and history go to the
Trash.

## Disk space

Each app adds under a megabyte, plus its own logins and history. Its cache is limited to
250 MB.

## Updating and uninstalling

AppFactory doesn't install updates itself. The first time it runs it asks whether to look for a
newer version from time to time. **App > Check for updates** asks right away. The quiet check runs
every day, week or month, as you choose under **Updates** in Preferences, and shows one
notification when a newer version is out; click it to open the download page. GitHub sees your
internet address and the name and version of AppFactory, nothing else. New versions are on the
[releases page](https://github.com/ojdorson/appfactory/releases). Double-click the downloaded
.hpkg to install it, or use `pkgman install /path/to/the-downloaded.hpkg`.

To uninstall, remove your apps here first, then uninstall AppFactory in HaikuDepot or with
`pkgman uninstall appfactory`. Apps you leave behind stay in the Deskbar menu but no longer
open.
