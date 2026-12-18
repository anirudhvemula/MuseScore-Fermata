// SPDX-License-Identifier: GPL-3.0-only
import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts

Item {
    id: root
    required property var model
    property int instrument: 0 // guitar, bass, violin, cello
    property int bassStrings: 4
    property int frets: 22
    signal fretsEdited(int value)
    signal stringsEdited(int value)
    readonly property var tunings: instrument === 0 ? [40,45,50,55,59,64]
        : instrument === 1 ? (bassStrings === 6 ? [23,28,33,38,43,48] : bassStrings === 5 ? [23,28,33,38,43] : [28,33,38,43])
        : instrument === 2 ? [55,62,69,76] : [36,43,50,57]
    readonly property bool fretted: instrument < 2
    readonly property int span: fretted ? frets : 24
    function noteName(p) {
        return ["C","C♯","D","E♭","E","F","F♯","G","A♭","A","B♭","B"][p % 12] + (Math.floor(p / 12) - 1)
    }
    function distance(n) { return 1 - Math.pow(2, -n / 12) }
    function xpos(n) { return 40 + (width - 52) * distance(n) / distance(span) }
    ColumnLayout {
        anchors.fill: parent
        spacing: 0
        RowLayout {
            Controls.Label { text: qsTr("Inferred positions"); Layout.fillWidth: true }
            Controls.ComboBox {
                visible: root.instrument === 0
                model: [12,19,22,24]
                currentIndex: [12,19,22,24].indexOf(root.frets)
                onActivated: root.fretsEdited(Number(currentValue))
            }
            Controls.ComboBox {
                visible: root.instrument === 1
                model: [4,5,6]
                currentIndex: root.bassStrings - 4
                onActivated: root.stringsEdited(Number(currentValue))
            }
        }
        Canvas {
            id: canvas
            Layout.fillWidth: true
            Layout.fillHeight: true
            onWidthChanged: requestPaint()
            onHeightChanged: requestPaint()
            onPaint: {
                const c = getContext("2d")
                c.clearRect(0, 0, width, height)
                c.fillStyle = "#151b20"; c.fillRect(0, 0, width, height)
                const top = 14, bottom = Math.max(top + 1, height - 18)
                const gradient = c.createLinearGradient(0, top, 0, bottom)
                gradient.addColorStop(0, root.fretted ? "#855b36" : "#40312b")
                gradient.addColorStop(1, root.fretted ? "#50361f" : "#211b19")
                c.fillStyle = gradient; c.fillRect(40, top, width - 52, bottom - top)
                const x = n => 40 + (width - 52) * root.distance(n) / root.distance(root.span)
                if (root.fretted) {
                    for (let n = 0; n <= root.span; ++n) {
                        c.fillStyle = n === 0 ? "#e7d5b4" : "#b9afa0"
                        c.fillRect(x(n) - 1, top, n === 0 ? 4 : 2, bottom - top)
                        if ([3,5,7,9,12,15,17,19,21,24].indexOf(n) >= 0) {
                            c.fillStyle = "#c5b28f"; c.beginPath()
                            c.arc((x(n-1)+x(n))/2, (top+bottom)/2, 2.5, 0, 2*Math.PI); c.fill()
                        }
                    }
                }
                const positions = root.model.instrumentPositions(root.instrument, root.bassStrings, root.span)
                for (let s = 0; s < root.tunings.length; ++s) {
                    const y = top + (bottom-top) * (s+0.5) / root.tunings.length
                    c.strokeStyle = "#d1c5ac"; c.lineWidth = 1 + (root.tunings.length-s)*0.35
                    c.beginPath(); c.moveTo(40,y); c.lineTo(width-12,y); c.stroke()
                    c.fillStyle = "#d9e2e6"; c.font = "11px sans-serif"; c.fillText(root.noteName(root.tunings[s]), 2, y+4)
                    for (let p of positions) {
                        if (p.stringIndex !== s) continue
                        const px = root.fretted && p.semitones > 0 ? (x(p.semitones-1)+x(p.semitones))/2 : x(p.semitones)
                        c.fillStyle = "#49d9ff"; c.beginPath(); c.arc(px,y,5,0,2*Math.PI); c.fill()
                    }
                }
                const bad = positions.filter(p => p.stringIndex < 0)
                if (bad.length) { c.fillStyle = "#ff7396"; c.fillText(qsTr("Unplayable: ") + bad.map(p => root.noteName(p.pitch)).join(", "), 40, 11) }
            }
            onVisibleChanged: if (visible) requestPaint()
            Connections { target: root.model; function onFrameChanged() { if (canvas.visible) canvas.requestPaint() } }
            Connections { target: root; function onInstrumentChanged() { canvas.requestPaint() }
                function onFretsChanged() { canvas.requestPaint() } function onBassStringsChanged() { canvas.requestPaint() } }
            MouseArea {
                anchors.fill: parent
                onClicked: function(mouse) {
                    if (mouse.x < 40) return
                    const s = Math.min(root.tunings.length-1, Math.max(0, Math.floor((mouse.y-14)/Math.max(1,height-32)*root.tunings.length)))
                    let best = 0, distance = Infinity
                    for (let n = 0; n <= root.span; ++n) {
                        const x = root.fretted && n > 0 ? (root.xpos(n - 1) + root.xpos(n)) / 2 : root.xpos(n)
                        const d = Math.abs(mouse.x - x)
                        if (d < distance) { distance = d; best = n }
                    }
                    root.model.audition(root.tunings[s]+best)
                }
            }
        }
    }
}
