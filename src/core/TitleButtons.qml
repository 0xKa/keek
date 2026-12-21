pragma Singleton
import QtQuick

QtObject {
    function label(name: string): string {
        switch (name) {
        case "search":
            return qsTr("Search");
        case "source":
            return qsTr("Source");
        case "copy":
            return qsTr("Copy");
        case "pin":
            return qsTr("Pin");
        case "close":
            return qsTr("Close");
        }
        return name;
    }

    function iconName(name: string): string {
        switch (name) {
        case "search":
            return "edit-find";
        case "source":
            return "format-text-code";
        case "copy":
            return "edit-copy";
        case "pin":
            return "window-pin";
        case "close":
            return "window-close";
        }
        return "";
    }

    function shortcut(name: string): string {
        switch (name) {
        case "search":
            return qsTr("Ctrl+F");
        case "source":
            return qsTr("Ctrl+U");
        case "pin":
            return qsTr("P");
        case "close":
            return qsTr("Esc");
        }
        return "";
    }
}
