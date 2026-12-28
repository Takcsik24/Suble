# Suble's AppImage: open the desktop's own file and folder pickers.
#
# Aegisub's Linux build shows the desktop's (GTK's) pickers. The AppImage's Qt reaches them through the
# XDG desktop portal, which shows GNOME's picker on GNOME and KDE's on KDE. Left to choose, Qt picks a
# theme by the desktop, such as gtk3 on GNOME, which the AppImage doesn't carry (it would bring a copy of
# GTK along), and falls back to a built-in one with no native pickers, so Qt's own picker opened. Here no
# theme, or one the AppImage doesn't carry, becomes the portal one; Qt still looks like the desktop, and
# with no portal running Qt shows its own picker, as before. (linuxdeploy-plugin-qt writes no hook of
# its own on Qt 6.)
# linuxdeploy's AppRun sources this with this_dir set to the AppImage's top folder.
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
