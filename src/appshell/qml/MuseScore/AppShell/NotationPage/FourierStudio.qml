// SPDX-License-Identifier: GPL-3.0-only
import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import Muse.Interactive as Interactive
import MuseScore.AppShell
import Muse.Ui
import Muse.UiComponents as MuseControls

Item {
    id: root
    required property var model
    required property var studio
    required property NavigationPanel navigationPanel
    property int selected: 0
    property string status: ""
    property bool waitingForCapture: false
    Connections {
        target: root.model
        function onFourierFrameCaptured() {
            if (root.waitingForCapture) {
                root.waitingForCapture = false
                Qt.callLater(function() {
                    root.status = root.studio.capturePitched ? qsTr("Captured frame")
                                  : qsTr("No stable pitch detected. Showing FFT reconstruction.")
                })
            }
        }
        function onLiveFourierFrameCleared() {
            if (root.waitingForCapture) {
                root.waitingForCapture = false
                root.status = qsTr("Capture stopped")
            }
        }
        function onFourierCaptureFailed() {
            root.waitingForCapture = false
            root.status = qsTr("Capture stopped or timed out")
        }
    }

    component WavePlot: Canvas {
        id: plot
        property var values: []
        property color ink: "#ffd166"
        property real displayGain: 1
        onValuesChanged: if (visible) requestPaint()
        onDisplayGainChanged: if (visible) requestPaint()
        onVisibleChanged: if (visible) requestPaint()
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        onPaint: {
            const c = getContext("2d")
            c.clearRect(0,0,width,height)
            c.fillStyle = "#151b20"; c.fillRect(0,0,width,height)
            c.strokeStyle = "#38444c"; c.beginPath(); c.moveTo(0,height/2); c.lineTo(width,height/2); c.stroke()
            if (!values.length) return
            c.strokeStyle = ink; c.lineWidth = 1.5; c.beginPath()
            for (let i = 0; i < values.length; ++i) {
                const x = i * width / Math.max(1,values.length-1)
                const y = height / 2 - Math.max(-1,Math.min(1,values[i] * displayGain)) * height * 0.45
                if (i === 0) c.moveTo(x,y); else c.lineTo(x,y)
            }
            c.stroke()
        }
    }

    component ControlsView: ColumnLayout {
        spacing: 5
        RowLayout {
            Layout.fillWidth: true
            Controls.ComboBox {
                model: [qsTr("Sine"),qsTr("Square"),qsTr("Sawtooth"),qsTr("Triangle")]
                onActivated: studio.preset(currentIndex)
            }
            Controls.ComboBox {
                model: [qsTr("Synthesis"),qsTr("Instrument analysis"),qsTr("FFT reconstruction")]
                currentIndex: studio.mode
                onActivated: studio.mode = currentIndex
            }
            Controls.Button { text: qsTr("Capture"); onClicked: {
                root.waitingForCapture = root.model.captureFourierFrame()
                root.status = root.waitingForCapture ? qsTr("Waiting for playback audio") : qsTr("Start playback with a waveform or spectrum enabled")
            } }
        }
        RowLayout {
            Controls.Label { text: qsTr("Fundamental Hz") }
            Controls.SpinBox { from: 20; to: 20000; value: Math.round(studio.frequency); editable: true; onValueModified: studio.frequency = value }
            Controls.Label { text: qsTr("Harmonics") }
            Controls.SpinBox { from: 1; to: 128; value: studio.count; editable: true; onValueModified: studio.count = value }
        }
        RowLayout {
            visible: studio.mode === 2
            Controls.Label { text: qsTr("Highest retained bin") }
            Controls.Slider { Layout.fillWidth: true; from: 0; to: Math.max(1, studio.maxCutoff); enabled: studio.maxCutoff > 0; stepSize: 1; value: studio.cutoff; onMoved: studio.cutoff = Math.round(value) }
        }
        WavePlot { Layout.fillWidth: true; Layout.preferredHeight: 90; values: studio.waveform }
        WavePlot { visible: studio.original.length > 0; Layout.fillWidth: true; Layout.preferredHeight: 65; values: studio.original; ink: "#49d9ff" }
        WavePlot { visible: studio.residual.length > 0; Layout.fillWidth: true; Layout.preferredHeight: 65; values: studio.residual; ink: "#ff7396" }
        Controls.Label { text: studio.metrics; visible: text.length > 0 }
        RowLayout {
            Controls.Label { text: qsTr("Harmonic") }
            Controls.SpinBox { from: 1; to: studio.count; value: root.selected + 1; onValueModified: root.selected = value - 1 }
            Controls.Button { text: qsTr("Solo"); onClicked: studio.solo(root.selected) }
            Controls.Button { text: qsTr("Enable all"); onClicked: studio.enableAll(true) }
            Controls.Button { text: qsTr("Disable all"); onClicked: studio.enableAll(false) }
        }
        RowLayout {
            visible: root.selected < studio.harmonics.length
            property var row: studio.harmonics[Math.min(root.selected,studio.harmonics.length-1)]
            Controls.Label { text: parent.row ? parent.row.note + " · " + parent.row.frequency.toFixed(2) + " Hz" : "" }
            Controls.CheckBox { text: qsTr("Enabled"); checked: parent.row ? parent.row.enabled : false
                onToggled: if (parent.row) studio.edit(root.selected,parent.row.amplitude,parent.row.phase,checked) }
        }
        RowLayout {
            property var row: studio.harmonics[Math.min(root.selected,studio.harmonics.length-1)]
            Controls.Label { text: qsTr("Amplitude") }
            Controls.Slider { Layout.fillWidth: true; from: 0; to: 2; value: parent.row ? parent.row.amplitude : 0
                onMoved: if (parent.row) studio.edit(root.selected,value,parent.row.phase,parent.row.enabled) }
        }
        RowLayout {
            property var row: studio.harmonics[Math.min(root.selected,studio.harmonics.length-1)]
            Controls.Label { text: qsTr("Phase °") }
            Controls.Slider { Layout.fillWidth: true; from: -180; to: 180; value: parent.row ? parent.row.phase : 0
                onMoved: if (parent.row) studio.edit(root.selected,parent.row.amplitude,value,parent.row.enabled) }
        }
        RowLayout {
            Controls.Label { text: qsTr("Export gain") }
            Controls.Slider { Layout.fillWidth: true; from: 0; to: 1; value: studio.gain; onMoved: studio.gain = value }
        }
        RowLayout {
            Controls.Button { text: qsTr("Save preset"); enabled: studio.mode !== 2; onClicked: savePreset.show() }
            Controls.Button { text: qsTr("Load"); onClicked: loadPreset.show() }
            Controls.Button { text: qsTr("WAV"); onClicked: wav.show() }
            Controls.Button { text: qsTr("Sonic Pi"); enabled: studio.mode !== 2; onClicked: ruby.show() }
        }
        Controls.Label {
            visible: studio.mode === 2
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: qsTr("Use WAV for FFT reconstruction. Presets and Sonic Pi use the harmonic editor.")
        }
        Controls.Label { text: root.status }
    }
    onStudioChanged: if (studio) selected = Math.min(selected, studio.count - 1)
    Connections {
        target: root.studio
        function onChanged() { root.selected = Math.max(0, Math.min(root.selected, root.studio.count - 1)) }
    }

    Rectangle { anchors.fill: parent; color: "#151b20" }
    ColumnLayout {
        anchors.fill: parent
        Rectangle {
            Layout.fillWidth: true; Layout.preferredHeight: 32
            color: "#252e35"
            RowLayout {
                anchors.fill: parent; anchors.leftMargin: 8
                Controls.Label { text: qsTr("Live Fourier reconstruction"); color: "#d9e3e8"; Layout.fillWidth: true; elide: Text.ElideRight }
                MuseControls.FlatButton {
                    navigation.panel: root.navigationPanel
                    navigation.order: 7
                    text: qsTr("Expand")
                    onClicked: expanded.open()
                }
            }
        }
        WavePlot { Layout.fillWidth: true; Layout.fillHeight: true; values: studio.liveReconstructed; displayGain: studio.liveDisplayGain }
        Controls.Label {
            Layout.fillWidth: true; wrapMode: Text.Wrap
            color: "#d9e3e8"
            text: studio.hasLiveFrame ? studio.liveMetrics + " · ×" + studio.liveDisplayGain.toFixed(1) : qsTr("Start playback to analyze audio")
        }
    }
    Controls.Dialog {
        focus: true
        id: expanded
        title: qsTr("Fourier Studio")
        modal: true
        width: Math.min(850, Controls.ApplicationWindow.window ? Controls.ApplicationWindow.window.width * 0.9 : 850)
        height: Math.min(850, Controls.ApplicationWindow.window ? Controls.ApplicationWindow.window.height * 0.9 : 850)
        anchors.centerIn: Controls.Overlay.overlay
        standardButtons: Controls.Dialog.Close
        contentItem: RowLayout {
            Controls.ScrollView {
                Layout.fillWidth: true; Layout.fillHeight: true
                contentWidth: availableWidth
                ControlsView { width: parent.width }
            }
            Controls.ScrollView {
                Layout.preferredWidth: 260; Layout.fillHeight: true
                contentWidth: availableWidth
                Column {
                    width: parent.width
                    Repeater {
                        model: studio.harmonics
                        delegate: Controls.ItemDelegate {
                            required property var modelData
                            required property int index
                            width: parent.width
                            text: "H" + modelData.number + "  " + modelData.frequency.toFixed(1) + " Hz  " + modelData.db.toFixed(1) + " dB"
                            highlighted: root.selected === index
                            onClicked: root.selected = index
                        }
                    }
                }
            }
        }
    }
    Interactive.FileDialog { id: savePreset; fileMode: Interactive.FileDialog.SaveFile; nameFilters: ["JSON (*.json)"]
        onClosed: if (ret && ret.errcode === 0) root.status = studio.savePreset(ret.value) ? qsTr("Preset saved") : qsTr("Could not save preset") }
    Interactive.FileDialog { id: loadPreset; nameFilters: ["JSON (*.json)"]
        onClosed: if (ret && ret.errcode === 0) root.status = studio.loadPreset(ret.value) ? qsTr("Preset loaded") : qsTr("Could not load preset") }
    Interactive.FileDialog { id: wav; fileMode: Interactive.FileDialog.SaveFile; nameFilters: ["WAV (*.wav)"]
        onClosed: if (ret && ret.errcode === 0) root.status = studio.exportWav(ret.value) ? qsTr("WAV saved") : qsTr("Could not save WAV") }
    Interactive.FileDialog { id: ruby; fileMode: Interactive.FileDialog.SaveFile; nameFilters: ["Sonic Pi Ruby Script (*.rb)"]
        onClosed: if (ret && ret.errcode === 0) root.status = studio.exportSonicPi(ret.value) ? qsTr("Script saved") : qsTr("Could not save script") }
}
