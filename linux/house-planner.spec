Name: house-planner
Version: %{version}
Release: 1
Summary: Plan a house, check it against local rules and walk through it
License: Proprietary
AutoReqProv: no
Requires: glibc >= 2.34
Recommends: vulkan-loader

%description
Draw a house on your own lot, check it against the building rules of your city,
furnish the rooms, walk through it in 3D and export drawings.

%install
cp -a %{tree}/usr %{buildroot}/

%files
/usr/bin/house-planner
/usr/share/applications/in.kubre.houseplanner.desktop
/usr/share/icons/hicolor/256x256/apps/in.kubre.houseplanner.png
/usr/share/house-planner
