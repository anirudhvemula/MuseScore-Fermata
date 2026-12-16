// SPDX-License-Identifier: GPL-3.0-only
import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import MuseScore.AppShell

Item {
    id: root
    required property var model
    required property int kind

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
                    text: root.kind === 0 ? qsTr("Instrument") : root.kind === 1 ? qsTr("Waveform") : qsTr("Frequency Spectrum")
                }
                Controls.ComboBox {
                    visible: root.kind === 0
                    Layout.preferredWidth: Math.min(170, root.width * 0.35)
                    model: root.model.tracks
                    currentIndex: root.model.selectedTrack
                    onActivated: function(index) { root.model.selectedTrack = index }
                }
                Controls.ToolButton {
                    id: settingsButton
                    text: qsTr("Settings")
                    onClicked: settingsPopup.open()
                    Controls.Popup {
                        id: settingsPopup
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
            visible: root.visible
        }
    }
}
