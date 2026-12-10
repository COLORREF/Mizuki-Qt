import QtQuick

Item {
    id: root
    clip: true
    property int currentSlot: 0
    property int previousSlot: -1
    property bool ready0: false
    property bool ready1: false
    property int revision: 0
    property real zoom: 1.03
    property real previousZoom: 1.13
    property real fade: 0
    Repeater {
        model: 2
        Image {
            required property int index
            anchors.fill: parent
            source: (index === 0 ? root.ready0 : root.ready1) ? "image://banner/" + index + "/" + root.revision : ""
            cache: false
            asynchronous: false
            fillMode: Image.PreserveAspectCrop
            smooth: true
            visible: index === root.currentSlot || index === root.previousSlot
            z: index === root.previousSlot ? 1 : 0
            opacity: index === root.previousSlot ? root.fade : 1
            scale: index === root.previousSlot ? root.previousZoom : root.zoom
        }
    }
}
