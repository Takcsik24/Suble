# Suble's AppImage: open the desktop's own file and folder pickers.
#
# Aegisub's Linux build shows the desktop's (GTK's) pickers. The AppImage's Qt reaches them through the
# XDG desktop portal, which shows GNOME's picker on GNOME and KDE's on KDE. linuxdeploy-plugin-qt's hook,
# which runs before this one, asks for Qt's gtk3 theme on GNOME and XFCE, but the AppImage doesn't carry
# it (it would bring a copy of GTK along), and with a theme it can't load Qt falls back to its own picker.
# So a theme the AppImage doesn't carry is swapped for the portal one; Qt still looks like the desktop,
# and with no portal running Qt shows its own picker, as before.
# (linuxdeploy's AppRun sources this with this_dir set to the AppImage's top folder.)
case "${QT_QPA_PLATFORMTHEME}" in
    "")
        export QT_QPA_PLATFORMTHEME=xdgdesktopportal
        ;;
    *)
        if [ ! -e "${this_dir}/usr/plugins/platformthemes/libq${QT_QPA_PLATFORMTHEME}.so" ]; then
            export QT_QPA_PLATFORMTHEME=xdgdesktopportal
        fi
        ;;
esac
