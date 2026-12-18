// SPDX-License-Identifier: GPL-3.0-only
import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import MuseScore.AppShell
import Muse.Ui
import Muse.UiComponents as MuseControls

Item {
    id: root
    required property var model
    required property var fourier
    required property int kind
    required property NavigationSection navigationSection
    NavigationPanel {
        id: panelNavigation
        section: root.navigationSection
        name: "FermataPanel" + root.kind
        order: 102 + root.kind
        direction: NavigationPanel.Horizontal
        enabled: root.visible
    }
    property int page: 0
    property int instrumentChoice: 0
    readonly property int instrumentType: {
        const track = model.selectedTrack
        const tracks = model.tracks
        return instrumentChoice === 0 ? model.automaticInstrument() : instrumentChoice - 1
    }
    property int fretCount: 22
    property int stringCount: 4

    function value(name) {
        const revision = model.revision
        return model.setting(name)
    }
    function choices(values, suffix) {
        return values.map(function(v) { return { label: String(v) + suffix, value: v } })
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0
        Controls.ToolBar {
            Layout.fillWidth: true
            implicitHeight: 32
            RowLayout {
                anchors.fill: parent
                spacing: 4
                Controls.Label {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    leftPadding: 8
                    elide: Text.ElideRight
                    text: root.kind === 0 ? qsTr("Instrument Lab") : root.kind === 1 ? qsTr("Waveform") : qsTr("Analysis")
                }
                Controls.ComboBox {
                    id: instrumentSelector
                    Accessible.name: qsTr("Instrument diagram")
                    NavigationControl {
                        name: "Instrument diagram"
                        panel: panelNavigation
                        order: 1
                        enabled: instrumentSelector.visible && instrumentSelector.enabled
                        onActiveChanged: if (active) instrumentSelector.forceActiveFocus()
                        onTriggered: instrumentSelector.popup.open()
                    }
                    visible: root.kind === 0
                    Layout.preferredWidth: Math.min(130, root.width * 0.27)
                    model: [qsTr("Auto"), qsTr("Piano"), qsTr("Guitar"), qsTr("Bass"), qsTr("Violin"), qsTr("Cello"), qsTr("Drums"), qsTr("Trumpet"), qsTr("Flute")]
                    currentIndex: root.instrumentChoice
                    onActivated: root.instrumentChoice = currentIndex
                }
                Controls.ComboBox {
                    id: waveSelector
                    Accessible.name: qsTr("Waveform display")
                    NavigationControl {
                        name: "Waveform display"
                        panel: panelNavigation
                        order: 2
                        enabled: waveSelector.visible && waveSelector.enabled
                        onActiveChanged: if (active) waveSelector.forceActiveFocus()
                        onTriggered: waveSelector.popup.open()
                    }
                    visible: root.kind === 1
                    Layout.preferredWidth: Math.min(155, root.width * 0.38)
                    model: [qsTr("Original"), qsTr("Reconstructed"), qsTr("Comparison")]
                    currentIndex: root.page
                    onActivated: root.page = currentIndex
                }
                Controls.ComboBox {
                    id: analysisSelector
                    Accessible.name: qsTr("Analysis display")
                    NavigationControl {
                        name: "Analysis display"
                        panel: panelNavigation
                        order: 3
                        enabled: analysisSelector.visible && analysisSelector.enabled
                        onActiveChanged: if (active) analysisSelector.forceActiveFocus()
                        onTriggered: analysisSelector.popup.open()
                    }
                    visible: root.kind === 2
                    Layout.preferredWidth: Math.min(150, root.width * 0.38)
                    model: [qsTr("Spectrum"), qsTr("Fourier Studio"), qsTr("Harmonic Analyzer")]
                    currentIndex: root.page
                    onActivated: root.page = currentIndex
                }
                Controls.ComboBox {
                    id: trackSelector
                    Accessible.name: qsTr("Instrument track")
                    NavigationControl {
                        name: "Instrument track"
                        panel: panelNavigation
                        order: 4
                        enabled: trackSelector.visible && trackSelector.enabled
                        onActiveChanged: if (active) trackSelector.forceActiveFocus()
                        onTriggered: trackSelector.popup.open()
                    }
                    visible: root.kind === 0
                    Layout.preferredWidth: Math.min(170, root.width * 0.35)
                    model: root.model.tracks
                    currentIndex: root.model.selectedTrack
                    onActivated: function(index) { root.model.selectedTrack = index }
                }
                MuseControls.FlatButton {
                    navigation.panel: panelNavigation
                    navigation.order: 5
                    visible: root.kind === 0
                    text: qsTr("Expand")
                    onClicked: instrumentDialog.open()
                }
                MuseControls.FlatButton {
                    navigation.panel: panelNavigation
                    navigation.order: 6
                    id: settingsButton
                    text: qsTr("Settings")
                    onClicked: settingsPopup.open()
                    Controls.Popup {
                        id: settingsPopup
                        focus: true
                        x: settingsButton.width - width
                        y: settingsButton.height
                        width: 260
                        padding: 8
                        closePolicy: Controls.Popup.CloseOnEscape | Controls.Popup.CloseOnPressOutside
                        contentItem: ColumnLayout {
                            spacing: 3
                            Controls.CheckBox {
                                visible: root.kind === 0
                                text: qsTr("Octave labels")
                                checked: root.value("labels")
                                onToggled: root.model.setSetting("labels", checked)
                            }
                            FermataChoiceMenu {
                                visible: root.kind === 0
                                title: qsTr("Look ahead")
                                viewModel: root.model
                                settingName: "lookAhead"
                                choices: root.choices([1, 2, 3, 5, 10], " s")
                            }
                            FermataChoiceMenu {
                                visible: root.kind === 1
                                title: qsTr("Time window")
                                viewModel: root.model
                                settingName: "waveMs"
                                choices: root.choices([10, 20, 30, 50, 100, 250], " ms")
                            }
                            FermataChoiceMenu {
                                visible: root.kind === 1
                                title: qsTr("Channel")
                                viewModel: root.model
                                settingName: "channel"
                                choices: [{label: qsTr("Mono"), value: 0}, {label: qsTr("Left"), value: 1}, {label: qsTr("Right"), value: 2}]
                            }
                            Controls.CheckBox {
                                visible: root.kind === 1
                                text: qsTr("Triggered display")
                                checked: root.value("triggered")
                                onToggled: root.model.setSetting("triggered", checked)
                            }
                            FermataChoiceMenu {
                                visible: root.kind === 1
                                title: qsTr("Amplitude gain")
                                viewModel: root.model
                                settingName: "gain"
                                choices: root.choices([0.25, 0.5, 1, 2, 4, 8], "x")
                            }
                            FermataChoiceMenu {
                                visible: root.kind === 2
                                title: qsTr("FFT size")
                                viewModel: root.model
                                settingName: "fftSize"
                                choices: root.choices([2048, 4096, 8192, 16384], "")
                            }
                            FermataChoiceMenu {
                                visible: root.kind === 2
                                title: qsTr("Frequency range")
                                viewModel: root.model
                                settingName: "frequencyRange"
                                choices: root.choices([500, 1000, 2500, 5000, 10000], " Hz")
                                    .concat([{label: qsTr("Full range"), value: 0}])
                            }
                            Controls.CheckBox {
                                visible: root.kind === 2
                                text: qsTr("Logarithmic frequency")
                                checked: root.value("logFrequency")
                                onToggled: root.model.setSetting("logFrequency", checked)
                            }
                            Controls.CheckBox {
                                visible: root.kind === 2
                                text: qsTr("Linear amplitude")
                                checked: root.value("linearAmplitude")
                                onToggled: root.model.setSetting("linearAmplitude", checked)
                            }
                            Controls.CheckBox {
                                visible: root.kind === 2
                                text: qsTr("Fundamental frequency")
                                checked: root.value("fundamental")
                                onToggled: root.model.setSetting("fundamental", checked)
                            }
                            Controls.CheckBox {
                                visible: root.kind === 2
                                text: qsTr("Harmonic markers")
                                checked: root.value("harmonics")
                                onToggled: root.model.setSetting("harmonics", checked)
                            }
                            Controls.CheckBox {
                                visible: root.kind === 2
                                text: qsTr("Peak hold")
                                checked: root.value("peakHold")
                                onToggled: root.model.setSetting("peakHold", checked)
                            }
                        }
                    }
                }
            }
        }
        FermataPlot {
            Layout.fillWidth: true
            Layout.fillHeight: true
            model: root.model
            kind: root.kind
            visible: root.visible && (root.kind === 0 ? root.instrumentType === 0 : root.page === 0)
        }
        ColumnLayout {
            visible: root.kind === 1 && root.page > 0
            Layout.fillWidth: true; Layout.fillHeight: true
            spacing: 2
            Controls.Label {
                Layout.fillWidth: true; wrapMode: Text.Wrap
                color: ui.theme.fontPrimaryColor
                text: !root.fourier.hasLiveFrame ? qsTr("Start playback to analyze audio")
                    : root.page === 1 ? qsTr("Reconstructed · 32 strongest FFT bins")
                    : qsTr("Original (cyan) · Reconstruction (yellow) · Error (pink)")
            }
            Canvas {
                id: comparison
                Layout.fillWidth: true; Layout.fillHeight: true
                onWidthChanged: requestPaint()
                onHeightChanged: requestPaint()
                onVisibleChanged: if (visible) requestPaint()
            Connections { target: root.fourier; function onLiveChanged() { if (comparison.visible) comparison.requestPaint() } }
                onPaint: {
                    const c = getContext("2d")
                    c.clearRect(0,0,width,height); c.fillStyle="#151b20"; c.fillRect(0,0,width,height)
                    function plot(values, color, center, scale) {
                        if (!values.length) return
                        c.strokeStyle=color; c.lineWidth=1.5; c.beginPath()
                        for (let i=0;i<values.length;++i) {
                            const x=width*i/Math.max(1,values.length-1), y=center-Math.max(-1,Math.min(1,values[i]*root.fourier.liveDisplayGain))*scale
                            if (!i) c.moveTo(x,y); else c.lineTo(x,y)
                        }
                        c.stroke()
                    }
                    if (!root.fourier.hasLiveFrame) return
                    if (root.page === 1) plot(root.fourier.liveReconstructed,"#ffd166",height/2,height*0.44)
                    else {
                        plot(root.fourier.liveOriginal,"#49d9ff",height*0.34,height*0.29)
                        plot(root.fourier.liveReconstructed,"#ffd166",height*0.34,height*0.29)
                        plot(root.fourier.liveResidual,"#ff7396",height*0.82,height*0.16)
                    }
                }
            }
            Controls.Label { visible: root.page === 2 && root.fourier.hasLiveFrame; color: ui.theme.fontPrimaryColor
                text: root.fourier.liveMetrics + " · ×" + root.fourier.liveDisplayGain.toFixed(1) }
        }
        InstrumentFingerboard {
            visible: root.kind === 0 && root.instrumentType > 0 && root.instrumentType < 5
            Layout.fillWidth: true; Layout.fillHeight: true
            model: root.model
            instrument: Math.max(0, root.instrumentType - 1)
            frets: root.fretCount
            bassStrings: root.stringCount
            onFretsEdited: function(value) { root.fretCount = value }
            onStringsEdited: function(value) { root.stringCount = value }
        }
        DrumKit {
            visible: root.kind === 0 && root.instrumentType === 5
            Layout.fillWidth: true; Layout.fillHeight: true
        }
        Trumpet {
            visible: root.kind === 0 && root.instrumentType === 6
            Layout.fillWidth: true; Layout.fillHeight: true
        }
        Flute {
            visible: root.kind === 0 && root.instrumentType === 7
            Layout.fillWidth: true; Layout.fillHeight: true
        }
        FourierStudio {
            navigationPanel: panelNavigation
            visible: root.kind === 2 && root.page === 1
            Layout.fillWidth: true; Layout.fillHeight: true
            model: root.model
            studio: root.fourier
        }
        ColumnLayout {
            visible: root.kind === 2 && root.page === 2
            Layout.fillWidth: true; Layout.fillHeight: true
            spacing: 2
            Controls.Label {
                Layout.fillWidth: true; wrapMode: Text.Wrap
                color: ui.theme.fontPrimaryColor
                text: !root.fourier.hasLiveFrame ? qsTr("Start playback to analyze audio")
                    : root.fourier.liveFundamental > 0 ? qsTr("Estimated fundamental: %1 Hz").arg(root.fourier.liveFundamental.toFixed(1))
                    : qsTr("Spectral peaks · no stable fundamental")
            }
            Canvas {
                id: peaksPlot
                Layout.fillWidth: true; Layout.fillHeight: true
                onWidthChanged: requestPaint()
                onHeightChanged: requestPaint()
                onVisibleChanged: if (visible) requestPaint()
                Connections { target: root.fourier; function onLiveChanged() { if (peaksPlot.visible) peaksPlot.requestPaint() } }
                onPaint: {
                    const c = getContext("2d")
                    c.clearRect(0,0,width,height); c.fillStyle="#151b20"; c.fillRect(0,0,width,height)
                    const peaks = root.fourier.livePeaks
                    if (!peaks.length) return
                    const bottom = Math.max(12,height-18)
                    for (const p of peaks) {
                        const x = 4 + Math.log(Math.max(20,Math.min(20000,p.frequency))/20)/Math.log(1000)*Math.max(1,width-8)
                        const bar = Math.max(2,Math.min(1,(p.db+80)/80)*Math.max(1,bottom-8))
                        c.fillStyle = p.harmonic > 0 ? "#ffd166" : "#49d9ff"
                        c.fillRect(x-2,bottom-bar,4,bar)
                        if (p.harmonic > 0) {
                            c.font="10px sans-serif"; c.textAlign="center"; c.fillText("H"+p.harmonic,x,Math.max(10,bottom-bar-3))
                        }
                    }
                    c.fillStyle="#aab8c2"; c.font="10px sans-serif"; c.textAlign="left"; c.fillText("20 Hz",4,height-3)
                    c.textAlign="right"; c.fillText("20 kHz",width-4,height-3)
                }
            }
        }
    }
    Controls.Dialog {
        id: instrumentDialog
        title: qsTr("Instrument Lab")
        modal: true
        focus: true
        width: Controls.ApplicationWindow.window ? Controls.ApplicationWindow.window.width * 0.95 : 800
        height: Controls.ApplicationWindow.window ? Controls.ApplicationWindow.window.height * 0.9 : 500
        anchors.centerIn: Controls.Overlay.overlay
        standardButtons: Controls.Dialog.Close
        contentItem: Loader {
            active: instrumentDialog.visible
            sourceComponent: Item {
                FermataPlot { anchors.fill: parent; visible: root.instrumentType === 0; model: root.model; kind: 0 }
                InstrumentFingerboard {
                    anchors.fill: parent; visible: root.instrumentType > 0 && root.instrumentType < 5
                    model: root.model; instrument: Math.max(0,root.instrumentType-1)
                    frets: root.fretCount; bassStrings: root.stringCount
                    onFretsEdited: function(value) { root.fretCount = value }
                    onStringsEdited: function(value) { root.stringCount = value }
                }
                DrumKit { anchors.fill: parent; visible: root.instrumentType === 5 }
                Trumpet { anchors.fill: parent; visible: root.instrumentType === 6 }
                Flute { anchors.fill: parent; visible: root.instrumentType === 7 }
            }
        }
    }
    component DrumKit: Canvas {
        id: kit
        // General MIDI pitches, with normalized positions and radii.
        readonly property var pieces: [
            {p:[35,36], x:0.50,y:0.76,r:0.16,n:"Kick"},
            {p:[37,38,39,40],x:0.32,y:0.56,r:0.13,n:"Snare"},
            {p:[48,50,60,61,62,63,64,65,66],x:0.42,y:0.28,r:0.11,n:"High tom"},
            {p:[45,47],x:0.60,y:0.28,r:0.12,n:"Mid tom"},
            {p:[41,43],x:0.76,y:0.58,r:0.14,n:"Floor tom"},
            {p:[42,44,46],x:0.16,y:0.49,r:0.12,n:"Hi-hat",metal:true},
            {p:[49,52,55,57],x:0.20,y:0.19,r:0.15,n:"Crash",metal:true},
            {p:[51,53,54,56,59],x:0.83,y:0.20,r:0.16,n:"Ride",metal:true}]
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        onVisibleChanged: if (visible) requestPaint()
        Connections { target: root.model; function onFrameChanged() { if (kit.visible) kit.requestPaint() } }
        onPaint: {
            const c = getContext("2d"), size = Math.min(width,height)
            c.clearRect(0,0,width,height); c.fillStyle = "#151b20"; c.fillRect(0,0,width,height)
            const hits = root.model.drumHits(root.instrumentChoice === 6)
            for (const piece of pieces) {
                let energy = 0
                for (const hit of hits) if (piece.p.indexOf(hit.pitch) >= 0) energy = Math.max(energy,1-hit.age/0.4)
                const x = width*piece.x, y = height*piece.y, r = size*piece.r*(1+0.035*energy)
                const g = c.createRadialGradient(x-r*0.3,y-r*0.3,1,x,y,r)
                g.addColorStop(0, piece.metal ? "#e5c776" : "#d9e3e8")
                g.addColorStop(1, piece.metal ? "#89642c" : "#52616b")
                c.fillStyle = g; c.beginPath(); c.arc(x,y,r,0,2*Math.PI); c.fill()
                c.strokeStyle = energy > 0 ? "#49d9ff" : "#a6b2b8"; c.lineWidth = 2+energy*4; c.stroke()
                c.fillStyle = "#172028"; c.font = "11px sans-serif"; c.textAlign = "center"; c.fillText(piece.n,x,y+4)
            }
        }
    }
    component Trumpet: Canvas {
        id: horn
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        onVisibleChanged: if (visible) requestPaint()
        Connections { target: root.model; function onFrameChanged() { if (horn.visible) horn.requestPaint() } }
        onPaint: {
            const c = getContext("2d")
            c.clearRect(0,0,width,height); c.fillStyle = "#151b20"; c.fillRect(0,0,width,height)
            const notes = root.model.trumpetNotes(), note = notes.length ? notes.reduce((a, b) => a.written > b.written ? a : b) : null
            const valves = note && note.valves >= 0 ? note.valves : 0
            c.save(); c.translate(width*0.06,height*0.12); c.scale(width*0.88/300,height*0.72/110)
            const brass = c.createLinearGradient(0,0,0,100)
            brass.addColorStop(0,"#f9dd85"); brass.addColorStop(0.45,"#a26b21"); brass.addColorStop(0.7,"#e6b956"); brass.addColorStop(1,"#78501e")
            c.strokeStyle = brass; c.lineWidth = 8; c.lineCap = "round"
            c.beginPath(); c.moveTo(10,32); c.lineTo(235,32); c.stroke()
            c.beginPath(); c.moveTo(215,32); c.lineTo(235,32); c.quadraticCurveTo(265,32,265,65)
            c.quadraticCurveTo(265,93,235,93); c.lineTo(69,93); c.quadraticCurveTo(44,93,44,68)
            c.quadraticCurveTo(44,48,68,48); c.lineTo(214,48); c.stroke()
            c.fillStyle = brass; c.beginPath(); c.moveTo(209,28); c.quadraticCurveTo(260,28,293,4)
            c.lineTo(293,59); c.quadraticCurveTo(260,36,209,36); c.fill()
            for (let i=0; i<3; ++i) {
                const x=100+i*29, down=(valves & (1<<i)) !== 0, y=down ? 18 : 8
                c.fillStyle=brass; c.fillRect(x,26,12,47); c.fillRect(x+4,y,4,25); c.fillRect(x-3,y-3,18,5)
                if (down) { c.fillStyle="#49d9ff"; c.fillRect(x-3,y-3,18,4) }
            }
            c.restore()
            c.fillStyle="#d9e3e8"; c.font="12px sans-serif"
            const names=["C","C♯","D","E♭","E","F","F♯","G","A♭","A","B♭","B"]
            const name = p => names[(p%12+12)%12] + (Math.floor(p/12)-1)
            let label = qsTr("Trumpet")
            if (note) label = note.valves < 0 ? qsTr("Outside chart range")
                : qsTr("Written ") + name(note.written) + qsTr(" · Sounds ") + name(note.pitch) + qsTr(" · Partial ") + note.partial
            if (notes.length > 1) label += qsTr(" · Highest of %1").arg(notes.length)
            c.fillText(label,8,height-5)
        }
    }
    component Flute: Canvas {
        id: flute
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        onVisibleChanged: if (visible) requestPaint()
        Connections { target: root.model; function onFrameChanged() { if (flute.visible) flute.requestPaint() } }
        onPaint: {
            const c = getContext("2d"), notes = root.model.fluteNotes(), note = notes.length ? notes.reduce((a, b) => a.written > b.written ? a : b) : null
            const keys = note && note.keys >= 0 ? note.keys : 0
            c.clearRect(0,0,width,height); c.fillStyle="#151b20"; c.fillRect(0,0,width,height)
            c.save(); c.translate(width*0.04,height*0.18); c.scale(width*0.92/320,height*0.62/80)
            const silver=c.createLinearGradient(0,22,0,53)
            silver.addColorStop(0,"#75838a"); silver.addColorStop(0.3,"#f5f8fa"); silver.addColorStop(0.7,"#aab7be"); silver.addColorStop(1,"#58666f")
            c.fillStyle=silver; c.fillRect(0,25,320,25)
            c.fillStyle="#57656e"; c.save(); c.translate(39,29); c.scale(2,1)
            c.beginPath(); c.arc(0,0,4,0,2*Math.PI); c.fill(); c.restore()
            c.fillStyle="#d6dfe4"; c.fillRect(64,19,3,36); c.fillRect(281,19,3,36)
            const positions=[94,116,138,161,184,207,229,251,290,307]
            const labels=["T","L1","L2","L3","G♯","R1","R2","R3","E♭","C♯","C"]
            for (let i=0;i<11;++i) {
                const x=i===10 ? 310 : i===9 ? 298 : positions[i], y=i===0 ? 56 : 36, active=(keys & (1<<i))!==0
                c.fillStyle=active ? "#49d9ff" : "#cad5da"; c.beginPath(); c.arc(x,y,i>8 ? 4.5 : 8,0,2*Math.PI); c.fill()
                c.fillStyle="#26333a"; c.font="7px sans-serif"; c.textAlign="center"; c.fillText(labels[i],x,y+2)
            }
            c.restore(); c.fillStyle="#d9e3e8"; c.font="12px sans-serif"; c.textAlign="left"
            const names=["C","C♯","D","E♭","E","F","F♯","G","A♭","A","B♭","B"]
            let label=qsTr("Boehm flute · C foot")
            if (note) label=note.keys < 0 ? qsTr("Outside chart range") : names[note.written%12]+(Math.floor(note.written/12)-1)
            if (notes.length>1) label+=qsTr(" · Highest of %1").arg(notes.length)
            c.fillText(label,8,height-5)
        }
    }
}
