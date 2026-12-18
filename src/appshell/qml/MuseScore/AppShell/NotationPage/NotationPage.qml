/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2024 MuseScore Limited and others
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 3 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Controls as Controls
import QtQuick.Layouts

import Muse.Ui
import Muse.UiComponents
import Muse.Dock
import Muse.Extensions
import MuseScore.AppShell

import MuseScore.NotationScene
import MuseScore.Palette
import MuseScore.PropertiesPanel
import MuseScore.InstrumentsScene
import MuseScore.Playback

DockPage {
    id: root

    objectName: "Notation"
    uri: "musescore://notation"

    required property NavigationSection topToolbarKeyNavSec

    property NotationPageModel pageModel: NotationPageModel {}

    // Dock panels and the central workspace have separate component scopes.
    property int scoreLayout: 0
    readonly property FermataViewModel fermataModel: FermataViewModel {
        id: fermata
        codeVisible: enabled && root.scoreLayout !== 0
        Component.onCompleted: init()
    }

    property NavigationSection noteInputKeyNavSec: NavigationSection {
        name: "NoteInputSection"
        order: 2
    }

    property NavigationSection keynavTopPanelSec: NavigationSection {
        name: "NavigationTopPanel"
        enabled: root.visible
        order: 3
    }

    property NavigationSection keynavLeftPanelSec: NavigationSection {
        name: "NavigationLeftPanel"
        enabled: root.visible
        order: 4
    }

    property NavigationSection keynavRightPanelSec: NavigationSection {
        name: "NavigationRightPanel"
        enabled: root.visible
        order: 6
    }

    property NavigationSection keynavBottomPanelSec: NavigationSection {
        name: "NavigationBottomPanel"
        enabled: root.visible
        order: 7
    }

    function navigationPanelSec(location) {
        switch(location) {
        case Location.Top: return keynavTopPanelSec
        case Location.Left: return keynavLeftPanelSec
        case Location.Right: return keynavRightPanelSec
        case Location.Bottom: return keynavBottomPanelSec
        }

        return null
    }

    onInited: {
        Qt.callLater(pageModel.init)
    }

    readonly property int verticalPanelDefaultWidth: 300

    readonly property int horizontalPanelMinHeight: 100
    readonly property int horizontalPanelMaxHeight: 520

    readonly property int panelMinDimension: 10
    readonly property int panelMaxDimension: 7500 //! NOTE: Value found experimentally - see issue #27770

    readonly property string verticalPanelsGroup: "VERTICAL_PANELS"
    readonly property string horizontalPanelsGroup: "HORIZONTAL_PANELS"

    readonly property var verticalPanelDropDestinations: [
        { "dock": root.centralDock, "dropLocation": Location.Left, "dropDistance": root.verticalPanelDefaultWidth },
        { "dock": root.centralDock, "dropLocation": Location.Right, "dropDistance": root.verticalPanelDefaultWidth }
    ]

    readonly property var horizontalPanelDropDestinations: [
        root.panelTopDropDestination,
        root.panelBottomDropDestination
    ]

    property var notationView: null

    mainToolBars: [
        DockToolBar {
            id: notationToolBar

            objectName: "notationToolBar"
            title: qsTrc("appshell", "Notation toolbar")

            floatable: false
            closable: false
            resizable: false
            separatorsVisible: false

            alignment: DockToolBarAlignment.Center
            contentBottomPadding: 2

            compactPriorityOrder: 1

            navigationSection: root.topToolbarKeyNavSec

            NotationToolBar {
                isCompactMode: notationToolBar.isCompact

                navigationPanel.section: notationToolBar.navigationSection
                navigationPanel.order: 2
            }
        },

        DockToolBar {
            id: playbackToolBar

            objectName: root.pageModel.playbackToolBarName()
            title: qsTrc("appshell", "Playback controls")

            separatorsVisible: false
            alignment: DockToolBarAlignment.Right
            resizable: !floating

            contentBottomPadding: floating ? 8 : 2
            contentTopPadding: floating ? 8 : 0

            dropDestinations: [
                { "dock": notationToolBar, "dropLocation": Location.Right }
            ]

            navigationSection: root.topToolbarKeyNavSec

            PlaybackToolBar {
                navigationPanelSection: playbackToolBar.navigationSection
                navigationPanelOrder: 3

                floating: playbackToolBar.floating
            }
        },

        DockToolBar {
            id: extDockToolBar

            objectName: root.pageModel.extensionsToolBarName()
            title: qsTrc("appshell", "Extensions toolbar")

            separatorsVisible: false
            orientation: Qt.Horizontal
            alignment: DockToolBarAlignment.Right

            contentBottomPadding: floating ? 8 : 2
            contentTopPadding: floating ? 8 : 0

            //! NOTE: Opened by page model when there are extensions with toolbar actions
            visible: false

            dropDestinations: [
                { "dock": notationToolBar, "dropLocation": Location.Right },
                { "dock": playbackToolBar, "dropLocation": Location.Right }
            ]

            navigationSection: root.topToolbarKeyNavSec

            ExtensionsToolBar {
                id: extToolBar

                navigationPanel.section: extDockToolBar.navigationSection
                navigationPanel.order: 4
            }
        },

        DockToolBar {
            id: undoRedoToolBar

            objectName: root.pageModel.undoRedoToolBarName()
            title: qsTrc("appshell", "Undo/redo")

            floatable: false
            closable: false
            resizable: false
            separatorsVisible: false

            alignment: DockToolBarAlignment.Right
            contentBottomPadding: 2

            navigationSection: root.topToolbarKeyNavSec

            UndoRedoToolBar {
                navigationPanel.section: undoRedoToolBar.navigationSection
                navigationPanel.order: 5
            }
        }
    ]

    toolBars: [
        DockToolBar {
            id: noteInputBar

            objectName: root.pageModel.noteInputBarName()
            title: qsTrc("appshell", "Note input")

            dropDestinations: [
                root.toolBarTopDropDestination,
                root.toolBarBottomDropDestination,
                root.toolBarLeftDropDestination,
                root.toolBarRightDropDestination
            ]

            thickness: orientation === Qt.Horizontal ? 40 : 76
            resizable: !floating

            navigationSection: root.noteInputKeyNavSec

            NoteInputBar {
                orientation: noteInputBar.orientation
                floating: noteInputBar.floating

                maximumWidth: noteInputBar.width
                maximumHeight: noteInputBar.height

                navigationPanel.section: noteInputBar.navigationSection
                navigationPanel.order: 1
            }
        }
    ]

    panels: [
        DockPanel {
            id: palettesPanel
            visible: !root.fermataModel.enabled

            objectName: root.pageModel.palettesPanelName()
            title: qsTrc("appshell", "Palettes")

            navigationSection: root.navigationPanelSec(palettesPanel.location)

            width: root.verticalPanelDefaultWidth
            minimumWidth: root.verticalPanelDefaultWidth
            maximumWidth: root.verticalPanelDefaultWidth

            minimumHeight: root.panelMinDimension
            maximumHeight: root.panelMaxDimension

            groupName: root.verticalPanelsGroup

            dropDestinations: root.verticalPanelDropDestinations

            PalettesPanel {
                navigationSection: palettesPanel.navigationSection
                navigationOrderStart: palettesPanel.contentNavigationPanelOrderStart

                Component.onCompleted: {
                    palettesPanel.contextMenuModel = contextMenuModel
                }
            }
        },

        DockPanel {
            id: layoutPanel
            visible: !root.fermataModel.enabled

            objectName: root.pageModel.layoutPanelName()
            title: qsTrc("appshell", "Layout")

            navigationSection: root.navigationPanelSec(layoutPanel.location)

            width: root.verticalPanelDefaultWidth
            minimumWidth: root.verticalPanelDefaultWidth
            maximumWidth: root.verticalPanelDefaultWidth

            minimumHeight: root.panelMinDimension
            maximumHeight: root.panelMaxDimension

            groupName: root.verticalPanelsGroup

            dropDestinations: root.verticalPanelDropDestinations

            LayoutPanel {
                navigationSection: layoutPanel.navigationSection
                navigationOrderStart: layoutPanel.contentNavigationPanelOrderStart

                Component.onCompleted: {
                    layoutPanel.contextMenuModel = contextMenuModel
                }
            }
        },

        DockPanel {
            id: propertiesPanel
            visible: !root.fermataModel.enabled

            objectName: root.pageModel.propertiesPanelName()
            title: qsTrc("appshell", "Properties")

            navigationSection: root.navigationPanelSec(propertiesPanel.location)

            width: root.verticalPanelDefaultWidth
            minimumWidth: root.verticalPanelDefaultWidth
            maximumWidth: root.verticalPanelDefaultWidth

            minimumHeight: root.panelMinDimension
            maximumHeight: root.panelMaxDimension

            groupName: root.verticalPanelsGroup

            dropDestinations: root.verticalPanelDropDestinations

            PropertiesPanel {
                navigationSection: propertiesPanel.navigationSection
                navigationOrderStart: propertiesPanel.contentNavigationPanelOrderStart
                notationView: root.notationView
            }
        },

        DockPanel {
            id: selectionFilterPanel

            objectName: root.pageModel.selectionFiltersPanelName()
            title: qsTrc("appshell", "Selection filter")

            navigationSection: root.navigationPanelSec(selectionFilterPanel.location)

            width: root.verticalPanelDefaultWidth
            minimumWidth: root.verticalPanelDefaultWidth
            maximumWidth: root.verticalPanelDefaultWidth

            minimumHeight: root.panelMinDimension
            maximumHeight: root.panelMaxDimension

            groupName: root.verticalPanelsGroup

            //! NOTE: hidden by default
            visible: false

            dropDestinations: root.verticalPanelDropDestinations

            SelectionFilterPanel {
                navigationSection: selectionFilterPanel.navigationSection
                navigationOrderStart: selectionFilterPanel.contentNavigationPanelOrderStart
            }
        },

        DockPanel {
            id: undoHistoryPanel

            objectName: root.pageModel.undoHistoryPanelName()
            title: qsTrc("notation", "History")

            navigationSection: root.navigationPanelSec(undoHistoryPanel.location)

            width: root.verticalPanelDefaultWidth
            minimumWidth: root.verticalPanelDefaultWidth
            maximumWidth: root.verticalPanelDefaultWidth

            minimumHeight: root.panelMinDimension
            maximumHeight: root.panelMaxDimension

            groupName: root.verticalPanelsGroup
            location: Location.Right

            //! NOTE: hidden by default
            visible: false

            dropDestinations: root.verticalPanelDropDestinations

            UndoHistoryPanel {
                navigationSection: undoHistoryPanel.navigationSection
                navigationOrderStart: undoHistoryPanel.contentNavigationPanelOrderStart
            }
        },
        
        // =============================================
        // Horizontal Panels
        // =============================================

        DockPanel {
            id: mixerPanel

            objectName: root.pageModel.mixerPanelName()
            title: qsTrc("appshell", "Mixer")

            height: 368
            minimumHeight: root.horizontalPanelMinHeight
            maximumHeight: root.horizontalPanelMaxHeight

            minimumWidth: root.panelMinDimension
            maximumWidth: root.panelMaxDimension

            groupName: root.horizontalPanelsGroup

            //! NOTE: hidden by default
            visible: false

            location: Location.Bottom

            dropDestinations: root.horizontalPanelDropDestinations

            navigationSection: root.navigationPanelSec(mixerPanel.location)

            MixerPanel {
                id: mixerPanelComponent

                navigationSection: mixerPanel.navigationSection
                contentNavigationPanelOrderStart: mixerPanel.contentNavigationPanelOrderStart

                Component.onCompleted: {
                    mixerPanel.contextMenuModel = contextMenuModel
                    mixerPanel.toolbarComponent = toolbarComponent
                }

                Component.onDestruction: {
                    mixerPanel.contextMenuModel = null
                    mixerPanel.toolbarComponent = null
                }

                onResizeRequested: function(newWidth, newHeight) {
                    mixerPanel.resize(newWidth, newHeight)
                }

                Connections {
                    target: mixerPanel
                    function onPanelShown() {
                        mixerPanelComponent.resizePanelToContentHeight()
                    }
                }
            }
        },

        DockPanel {
            id: pianoKeyboardPanel

            objectName: root.pageModel.pianoKeyboardPanelName()
            title: qsTrc("appshell", "Piano keyboard")

            height: 200
            minimumHeight: root.horizontalPanelMinHeight
            maximumHeight: root.horizontalPanelMaxHeight

            minimumWidth: root.panelMinDimension
            maximumWidth: root.panelMaxDimension

            groupName: root.horizontalPanelsGroup

            //! NOTE: hidden by default
            visible: false

            location: Location.Bottom

            dropDestinations: root.horizontalPanelDropDestinations

            navigationSection: root.navigationPanelSec(pianoKeyboardPanel.location)

            PianoKeyboardPanel {
                navigationSection: pianoKeyboardPanel.navigationSection
                contentNavigationPanelOrderStart: pianoKeyboardPanel.contentNavigationPanelOrderStart

                Component.onCompleted: {
                    pianoKeyboardPanel.contextMenuModel = contextMenuModel
                }
            }
        },

        DockPanel {
            id: timelinePanel

            objectName: root.pageModel.timelinePanelName()
            title: qsTrc("appshell", "Timeline")

            height: 200
            minimumHeight: root.horizontalPanelMinHeight
            maximumHeight: root.horizontalPanelMaxHeight

            minimumWidth: root.panelMinDimension
            maximumWidth: root.panelMaxDimension

            groupName: root.horizontalPanelsGroup

            //! NOTE: hidden by default
            visible: false

            location: Location.Bottom

            dropDestinations: root.horizontalPanelDropDestinations

            navigationSection: root.navigationPanelSec(timelinePanel.location)

            Timeline {
                navigationSection: timelinePanel.navigationSection
                contentNavigationPanelOrderStart: timelinePanel.contentNavigationPanelOrderStart
            }
        },

        DockPanel {
            id: percussionPanel

            objectName: root.pageModel.percussionPanelName()
            title: qsTrc("appshell", "Percussion")

            height: 200
            minimumHeight: root.horizontalPanelMinHeight
            maximumHeight: root.horizontalPanelMaxHeight

            minimumWidth: root.panelMinDimension
            maximumWidth: root.panelMaxDimension

            groupName: root.horizontalPanelsGroup

            //! NOTE: hidden by default
            visible: false

            location: Location.Bottom

            dropDestinations: root.horizontalPanelDropDestinations

            navigationSection: root.navigationPanelSec(percussionPanel.location)

            PercussionPanel {
                id: percussionComponent

                navigationSection: percussionPanel.navigationSection
                contentNavigationPanelOrderStart: percussionPanel.contentNavigationPanelOrderStart

                Component.onCompleted: {
                    percussionPanel.toolbarComponent = toolbarComponent
                }

                Component.onDestruction: {
                    percussionPanel.toolbarComponent = null
                }

                onResizeRequested: function(newWidth, newHeight) {
                    percussionPanel.resize(newWidth, newHeight)
                }

                Connections {
                    target: percussionPanel
                    function onPanelShown() {
                        percussionComponent.resizePanelToContentHeight()
                    }
                }
            }
        }
    ]

    central: Item {
        id: workspace
        NavigationPanel {
            id: workspaceNavigation
            name: "Fermata workspace"
            section: root.keynavTopPanelSec
            order: 100
            direction: NavigationPanel.Horizontal
            enabled: fermata.enabled && workspace.visible
        }
        readonly property real scoreSplitRatio: workspace.value("scoreSplitRatio")
        Connections {
            target: root
            function onScoreLayoutChanged() { Qt.callLater(workspace.applyFermataLayout) }
        }

        FourierModel { id: labFourier }
        readonly property bool showLiveFourier: (wave.visible && wave.page > 0)
                                                || (spectrum.visible && spectrum.page > 0)
        onShowLiveFourierChanged: if (showLiveFourier && labFourier && fermata) labFourier.updateLiveFrame(fermata)
        function applyFermataLayout() {
            if (!leftColumn || !rightColumn || !scoreArea || !instrument || !wave || !spectrum) return
            if (!fermata.enabled || columns.resizing || leftColumn.resizing || rightColumn.resizing || scoreArea.resizing) return
            const columnWidth = Math.max(0, columns.width - (rightColumn.visible ? 4 : 0))
            const leftHeight = Math.max(0, leftColumn.height - (instrument.visible ? 4 : 0))
            const rightHeight = Math.max(0, rightColumn.height - (wave.visible && spectrum.visible ? 4 : 0))
            const scoreWidth = Math.max(0, scoreArea.width - (notationView.visible && codeView.visible ? 4 : 0))
            leftColumn.SplitView.preferredWidth = columnWidth * (rightColumn.visible ? fermata.horizontal : 1)
            rightColumn.SplitView.preferredWidth = columnWidth * (1 - fermata.horizontal)
            scoreArea.SplitView.preferredHeight = leftHeight * (instrument.visible ? fermata.leftVertical : 1)
            instrument.SplitView.preferredHeight = leftHeight * (1 - fermata.leftVertical)
            wave.SplitView.preferredHeight = rightHeight * (spectrum.visible ? fermata.rightVertical : 1)
            spectrum.SplitView.preferredHeight = rightHeight * (1 - fermata.rightVertical)
            notationView.SplitView.preferredWidth = scoreWidth * (codeView.visible ? scoreSplitRatio : 1)
            codeView.SplitView.preferredWidth = scoreWidth * (notationView.visible ? 1 - scoreSplitRatio : 1)
        }
        Connections {
            target: fermata
            function onSettingsChanged() { Qt.callLater(workspace.applyFermataLayout) }
        }
        Connections {
            target: fermata
            function onLiveFourierFrameUpdated() { if (workspace.showLiveFourier) labFourier.updateLiveFrame(fermata) }
            function onLiveFourierFrameCleared() { labFourier.clearLiveFrame() }
            function onFourierFrameCaptured() { labFourier.acceptCapture(fermata) }
        }

        function value(name) {
            const revision = fermata.revision
            return fermata.setting(name)
        }

        ColumnLayout {
            anchors.fill: parent
            spacing: 0

            ToolBar {
                visible: fermata.enabled
                Layout.fillWidth: true
                implicitHeight: 32

                RowLayout {
                    anchors.fill: parent
                    Label { text: qsTr("Fermata View"); leftPadding: 8 }
                    Controls.ComboBox {
                        id: scoreLayoutSelector
                        Accessible.name: qsTr("Score layout")
                        NavigationControl {
                            name: "Score layout"
                            panel: workspaceNavigation
                            order: 1
                            enabled: scoreLayoutSelector.visible && scoreLayoutSelector.enabled
                            onActiveChanged: if (active) scoreLayoutSelector.forceActiveFocus()
                            onTriggered: scoreLayoutSelector.popup.open()
                        }
                        model: [qsTr("Score"), qsTr("Sonic Pi Code"), qsTr("Score + Code")]
                        currentIndex: root.scoreLayout
                        onActivated: root.scoreLayout = currentIndex
                    }
                    FlatButton {
                        navigation.panel: workspaceNavigation
                        navigation.order: 2
                        text: qsTr("Panels and settings")
                        onClicked: workspaceMenu.open()
                        Controls.Menu {
                            id: workspaceMenu
                            Controls.MenuItem {
                                text: qsTr("Instrument")
                                checkable: true
                                checked: workspace.value("instrument")
                                onClicked: fermata.setSetting("instrument", checked)
                            }
                            Controls.MenuItem {
                                text: qsTr("Waveform")
                                checkable: true
                                checked: workspace.value("waveform")
                                onClicked: fermata.setSetting("waveform", checked)
                            }
                            Controls.MenuItem {
                                text: qsTr("Frequency Spectrum")
                                checkable: true
                                checked: workspace.value("spectrum")
                                onClicked: fermata.setSetting("spectrum", checked)
                            }
                            Controls.MenuSeparator {}
                            Controls.MenuItem {
                                text: qsTr("Reset layout")
                                onClicked: { fermata.resetLayout(); Qt.callLater(workspace.applyFermataLayout) }
                            }
                        }
                    }
                    Item { Layout.fillWidth: true }
                }
            }

            SplitView {
                id: columns
                Layout.fillWidth: true
                Layout.fillHeight: true
                orientation: Qt.Horizontal
                handle: Rectangle { implicitWidth: 4; color: "#39434A" }
                onWidthChanged: Qt.callLater(workspace.applyFermataLayout)
                onResizingChanged: if (!resizing && fermata.enabled && rightColumn.visible) {
                    fermata.saveLayout(leftColumn.width / Math.max(1, width - 4), fermata.leftVertical, fermata.rightVertical)
                }

                SplitView {
                    id: leftColumn
                    orientation: Qt.Vertical
                    SplitView.fillWidth: true
                    SplitView.fillHeight: true
                    SplitView.minimumWidth: 180
                    onHeightChanged: Qt.callLater(workspace.applyFermataLayout)
                    handle: Rectangle { implicitHeight: 4; color: "#39434A" }
                    function ratio() { return scoreArea.height / Math.max(1, height - 4) }
                    onResizingChanged: if (!resizing && fermata.enabled && instrument.visible && scoreArea.visible) {
                        fermata.saveLayout(fermata.horizontal, ratio(), fermata.rightVertical)
                    }

                    SplitView {
                        id: scoreArea
                        orientation: Qt.Horizontal
                        SplitView.fillWidth: true
                        SplitView.fillHeight: true
                        SplitView.minimumHeight: 100
                        handle: Rectangle { implicitWidth: 4; color: "#39434A" }
                        onWidthChanged: Qt.callLater(workspace.applyFermataLayout)
                        onResizingChanged: if (!resizing && notationView.visible && codeView.visible) {
                            fermata.setSetting("scoreSplitRatio", notationView.width / Math.max(1, width - 4))
                        }
                    NotationView {
                        id: notationView
                        name: "MainNotationView"
                        visible: !fermata.enabled || root.scoreLayout !== 1
                        SplitView.fillWidth: true
                        SplitView.fillHeight: true
                        SplitView.minimumWidth: 100
                        isNavigatorVisible: root.pageModel.isNavigatorVisible
                        isBraillePanelVisible: root.pageModel.isBraillePanelVisible
                        isMainView: true

                        Component.onCompleted: {
                            root.notationView = notationView.paintView
                            root.setDefaultNavigationControl(notationView.defaultNavigationControl)
                        }
                        Component.onDestruction: root.setDefaultNavigationControl(null)
                    }
                    SonicPiCode {
                        navigationSection: root.keynavTopPanelSec
                        id: codeView
                        visible: fermata.codeVisible
                        model: fermata
                        SplitView.fillWidth: true
                        SplitView.fillHeight: true
                        SplitView.minimumWidth: 120
                    }
                    }

                    FermataPanel {
                        navigationSection: root.keynavTopPanelSec
                        id: instrument
                        visible: fermata.enabled && workspace.value("instrument")
                        model: fermata
                        fourier: labFourier
                        kind: 0
                        SplitView.fillWidth: true
                        SplitView.minimumHeight: 90
                    }
                }

                SplitView {
                    id: rightColumn
                    orientation: Qt.Vertical
                    visible: fermata.enabled && (workspace.value("waveform") || workspace.value("spectrum"))
                    SplitView.fillHeight: true
                    SplitView.minimumWidth: 130
                    onHeightChanged: Qt.callLater(workspace.applyFermataLayout)
                    handle: Rectangle { implicitHeight: 4; color: "#39434A" }
                    function ratio() { return wave.height / Math.max(1, height - 4) }
                    onResizingChanged: if (!resizing && wave.visible && spectrum.visible) {
                        fermata.saveLayout(fermata.horizontal, fermata.leftVertical, ratio())
                    }

                    FermataPanel {
                        navigationSection: root.keynavTopPanelSec
                        id: wave
                        visible: workspace.value("waveform")
                        model: fermata
                        fourier: labFourier
                        kind: 1
                        SplitView.fillWidth: true
                        SplitView.minimumHeight: 85
                    }
                    FermataPanel {
                        navigationSection: root.keynavTopPanelSec
                        id: spectrum
                        visible: workspace.value("spectrum")
                        model: fermata
                        fourier: labFourier
                        kind: 2
                        SplitView.fillWidth: true
                        SplitView.fillHeight: true
                        SplitView.minimumHeight: 100
                    }
                }
            }
        }
    }

    statusBar: DockStatusBar {
        objectName: root.pageModel.statusBarName()

        navigationSection: content.navigationSection

        NotationStatusBar {
            id: content
        }
    }

    tours: [
        {
            "eventCode": "online_sounds_added",
            "tour": {
                "id": "online-sounds-first-use",
                "steps": [
                    {
                        "title": qsTrc("playback", "This sound processes online"),
                        "description": qsTrc("playback", "Audio is processed in the background while you work. To trigger processing yourself, turn off automatic processing in Preferences > Audio & MIDI > Online sounds."),
                        "controlUri": "control://NotationStatusBar/NotationStatusBar/OnlineSoundsStatusView",
                        "previewImageOrGifUrl": "qrc:/resources/OnlineSoundsPreview.gif",
                        "videoExplanationUrl": "https://youtu.be/hQ4YqmHM3BE?utm_source=mss-app-yt-4.6-cantai&utm_medium=mss-app-yt-4.6-cantai&utm_campaign=mss-app-yt-4.6-cantai"
                    }
                ]
            }
        },
        {
            "eventCode": "online_sounds_manual_processing_allowed",
            "tour": {
                "id": "online-sounds-manual-process",
                "steps": [
                    {
                        "title": qsTrc("playback", "Online sounds"),
                        "description": qsTrc("playback", "Click to manually process online sounds."),
                        "controlUri": "control://NotationStatusBar/NotationStatusBar/OnlineSoundsStatusView",
                    }
                ]
            }
        },
    ]
}
