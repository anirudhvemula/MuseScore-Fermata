// SPDX-License-Identifier: GPL-3.0-only
import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import Muse.Interactive as Interactive
import Muse.Ui
import Muse.UiComponents as MuseControls

Item {
    id: root
    required property var model
    required property NavigationSection navigationSection
    NavigationPanel {
        id: codeNavigation
        section: root.navigationSection
        name: "Sonic Pi Code"
        order: 101
        enabled: root.visible
        direction: NavigationPanel.Horizontal
    }
    property int fontSize: 13
    property bool saveFailed: false
    property string runCommand: ""
    readonly property var activeLines: model.activeCodeLines
    readonly property int activeLine: model.activeCodeLine
    function escapeHtml(s) { return s.replace(/&/g,"&amp;").replace(/</g,"&lt;").replace(/>/g,"&gt;") }
    function highlight(s) {
        const safe = escapeHtml(s).replace(/^ +/, spaces => "&nbsp;".repeat(spaces.length))
        if (s.trim().startsWith("#")) return '<span style="color:#829b89">' + safe + '</span>'
        return safe.replace(/\b(use_bpm|use_debug|in_thread|use_synth|synth|play|sample|sleep|times|lambda|each_slice|seq|do|if|else|end)\b/g, '<span style="color:#56aee5">$1</span>')
    }
    function copyText(value) {
        copyArea.text = value
        copyArea.selectAll()
        copyArea.copy()
    }
    Connections {
        target: root.model
        function onCodeChanged() {
            root.runCommand = ""
            root.saveFailed = false
        }
    }
    ColumnLayout {
        anchors.fill: parent
        spacing: 2
        RowLayout {
            Controls.Label { text: qsTr("Sonic Pi Code"); Layout.fillWidth: true }
            MuseControls.FlatButton {
                navigation.panel: codeNavigation
                navigation.order: 1
                text: "−"
                onClicked: root.fontSize = Math.max(9,root.fontSize-1)
            }
            MuseControls.FlatButton {
                navigation.panel: codeNavigation
                navigation.order: 2
                text: "+"
                onClicked: root.fontSize = Math.min(28,root.fontSize+1)
            }
            MuseControls.FlatButton {
                navigation.panel: codeNavigation
                navigation.order: 3
                text: qsTr("Copy")
                enabled: root.model.code.length > 0
                onClicked: root.copyText(root.model.code)
            }
            MuseControls.FlatButton {
                navigation.panel: codeNavigation
                navigation.order: 4
                text: qsTr("Save")
                enabled: root.model.code.length > 0
                onClicked: saveDialog.show()
            }
        }
        Controls.Label {
            Layout.fillWidth: true
            visible: root.model.code.length >= 8192 && !root.runCommand.length && !root.saveFailed
            text: qsTr("For large scores, save the script and copy the run_file command into Sonic Pi.")
            wrapMode: Text.Wrap
        }
        RowLayout {
            visible: root.runCommand.length > 0
            Layout.fillWidth: true
            MuseControls.FlatButton {
                navigation.panel: codeNavigation
                navigation.order: 5
                text: qsTr("Copy run_file")
                onClicked: root.copyText(root.runCommand)
            }
            Controls.Label {
                Layout.fillWidth: true
                text: root.runCommand
                textFormat: Text.PlainText
                elide: Text.ElideMiddle
            }
        }
        Controls.Label {
            Layout.fillWidth: true
            visible: root.saveFailed || !root.model.code.length
            text: root.saveFailed ? qsTr("Could not save script") : qsTr("No playable notes to export")
            wrapMode: Text.Wrap
        }
        ListView {
            id: lines
            Layout.fillWidth: true; Layout.fillHeight: true
            clip: true
            model: root.model.code.length ? root.model.code.replace(/\n$/, "").split("\n") : []
            delegate: Rectangle {
                required property int index
                required property string modelData
                width: lines.width
                height: Math.max(20, root.fontSize + 7)
                color: root.activeLines.indexOf(index) >= 0 ? "#405363" : "transparent"
                Row {
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 8
                    Text { width: 35; text: index + 1; horizontalAlignment: Text.AlignRight; color: "#82919b"; font.pixelSize: root.fontSize }
                    Text { text: root.highlight(modelData); color: "#9aaab6"
                        font.family: "monospace"; font.pixelSize: root.fontSize; textFormat: Text.RichText }
                }
            }
        }
    }
    TextEdit { id: copyArea; visible: false; textFormat: TextEdit.PlainText; readOnly: true }
    function followPlayback() {
        if (root.visible && lines && activeLine >= 0 && !lines.moving && !lines.dragging && !lines.flicking)
            lines.positionViewAtIndex(activeLine, ListView.Contain)
    }
    onActiveLineChanged: followPlayback()
    onVisibleChanged: if (visible) Qt.callLater(followPlayback)
    Interactive.FileDialog {
        id: saveDialog
        fileMode: Interactive.FileDialog.SaveFile
        nameFilters: ["Sonic Pi Ruby Script (*.rb)"]
        onClosed: {
            if (ret && ret.errcode === 0) {
                root.runCommand = root.model.saveCode(ret.value)
                root.saveFailed = !root.runCommand.length
            }
        }
    }
}
