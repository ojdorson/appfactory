#!/bin/sh
# Run on Haiku from anywhere: builds from clean and writes the .hpkg into the
# directory given, or the current one.
set -e
out=$(cd "${1:-.}" && pwd)
cd "$(dirname "$0")/.."
rm -rf objects.*
make

stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT
app="$stage/apps/AppFactory"
mkdir -p "$app" "$stage/data/deskbar/menu/Applications" \
	"$stage/documentation/packages/appfactory"
cp -a objects.*/AppFactory objects.*/libfactoryshim.so "$app/"
# strip drops the resources (icon, version), so they go back in afterwards, with the
# pictures the shortcut window shows
strip "$app/AppFactory"
xres -o "$app/AppFactory" objects.*/AppFactory.rsrc \
	-a RAWT:100:"launcher list" res/launcher-list.png \
	-a RAWT:101:"launcher ring" res/launcher-ring.png
mimeset -f "$app/AppFactory"
ln -s ../../../../apps/AppFactory/AppFactory "$stage/data/deskbar/menu/Applications/App Factory"
cp README.md LICENSE docs/user-guide.md docs/index.html "$stage/documentation/packages/appfactory/"
cp -r docs/screenshots "$stage/documentation/packages/appfactory/"
cp packaging/PackageInfo "$stage/.PackageInfo"

version=$(awk '$1 == "version" { print $2; exit }' packaging/PackageInfo)
package create -C "$stage" "$out/appfactory-$version-x86_64.hpkg"

# a second program with the same signature would show up beside the installed one
rm -rf objects.*
