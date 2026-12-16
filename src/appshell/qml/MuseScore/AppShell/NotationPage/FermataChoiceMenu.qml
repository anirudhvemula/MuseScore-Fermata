// SPDX-License-Identifier: GPL-3.0-only
import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts

RowLayout {
    id: root
    required property var viewModel
    required property string settingName
    required property var choices
    property string title
    Controls.Label {
        text: root.title
        Layout.fillWidth: true
    }
    Controls.ComboBox {
        Layout.preferredWidth: 110
        model: root.choices
        textRole: "label"
        currentIndex: {
            const revision = root.viewModel.revision
            const value = root.viewModel.setting(root.settingName)
            return root.choices.findIndex(function(item) { return item.value === value })
        }
        onActivated: function(index) { root.viewModel.setSetting(root.settingName, root.choices[index].value) }
    }
}
