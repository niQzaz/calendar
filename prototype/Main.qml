import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: root
    visible: true
    width: 920
    height: 760
    title: "Calendar — CAL-01"
    color: "#11131c"
    palette.window: "#11131c"
    palette.windowText: "#e2e5f0"
    palette.text: "#e2e5f0"
    palette.button: "#282d3e"
    palette.buttonText: "#e2e5f0"
    palette.base: "#1b1e2a"
    palette.highlight: "#89b4fa"
    property color surface: "#1b1e2a"
    property color muted: "#a6adc8"
    property color ink: "#e2e5f0"
    property color accent: "#89b4fa"
    property int selectedId: -1
    property string selectedDate: ""
    property var selected: {
        const items = demoController.events
        for (let i = 0; i < items.length; ++i)
            if (items[i].eventId === selectedId && items[i].date === selectedDate)
                return items[i]
        return null
    }
    ScrollView {
        anchors.fill: parent
        anchors.margins: 12
        contentWidth: availableWidth
        ColumnLayout {
            width: root.width - 32
            spacing: 12
            Label { text: "CALENDAR / NOW"; color: root.accent; font.pixelSize: 20; font.bold: true }
            Label {
                text: "Демо • 14 декабря 2026, 10:05 • временная база"
                color: root.muted; wrapMode: Text.WordWrap; Layout.fillWidth: true
            }
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: nowCards.implicitHeight + 24
                color: root.surface; radius: 12
                ColumnLayout {
                    id: nowCards
                    anchors.fill: parent; anchors.margins: 12
                    Label { text: "Сейчас"; color: root.muted }
                    Label { text: demoController.currentTitle; color: root.ink; font.pixelSize: 24; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                    Label { text: "Далее: " + demoController.nextTitle; color: root.ink; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                    Label { text: "Пропущено: " + demoController.missedCount; color: root.muted }
                }
            }
            Label { text: "Расписание дня"; color: root.ink; font.pixelSize: 18 }
            Rectangle {
                Layout.fillWidth: true; Layout.preferredHeight: 340
                color: root.surface; radius: 10; clip: true
                Flickable {
                    id: grid
                    anchors.fill: parent; anchors.margins: 6
                    contentWidth: width; contentHeight: 1440
                    contentY: 480; clip: true
                    boundsBehavior: Flickable.StopAtBounds
                    ScrollBar.vertical: ScrollBar {}
                    Item {
                        id: timeline
                        width: grid.width; height: 1440
                        Repeater {
                            model: 24
                            delegate: Item {
                                required property int index
                                y: index * 60; width: timeline.width; height: 60
                                Label { text: String(parent.index).padStart(2, "0") + ":00"; color: root.muted; font.pixelSize: 11 }
                                Rectangle { x: 50; width: parent.width - 60; height: 1; color: "#393e50" }
                            }
                        }
                        Repeater {
                            model: demoController.events
                            delegate: Rectangle {
                                required property var modelData
                                x: 52 + modelData.lane * (timeline.width - 64) / modelData.lanes
                                y: modelData.startMinute
                                width: Math.max(1, (timeline.width - 64) / modelData.lanes - 3)
                                height: Math.max(1, modelData.endMinute - modelData.startMinute)
                                radius: 5; clip: true
                                color: root.selectedId === modelData.eventId && root.selectedDate === modelData.date ? "#425775" : "#303b54"
                                border.color: root.accent
                                Label {
                                    anchors.fill: parent; anchors.margins: 4
                                    text: modelData.title + "\n" + modelData.timeLabel
                                    color: root.ink; font.pixelSize: 11; elide: Text.ElideRight
                                }
                                TapHandler {
                                    onTapped: {
                                        root.selectedId = parent.modelData.eventId
                                        root.selectedDate = parent.modelData.date
                                    }
                                }
                            }
                        }
                        Rectangle { x: 50; y: 605; width: timeline.width - 60; height: 2; color: "#f38ba8" }
                    }
                }
            }
            Label { text: "События • выбери карточку"; color: root.muted }
            Repeater {
                model: demoController.events
                delegate: Button {
                    required property var modelData
                    Layout.fillWidth: true
                    text: modelData.timeLabel + "  " + modelData.title + " · " + modelData.status + " · P:" + modelData.pomodoros
                    highlighted: root.selectedId === modelData.eventId && root.selectedDate === modelData.date
                    onClicked: {
                        root.selectedId = modelData.eventId
                        root.selectedDate = modelData.date
                    }
                }
            }
            Flow {
                Layout.fillWidth: true; spacing: 8
                Button { text: "Начать"; enabled: root.selected !== null && root.selected.canStart; onClicked: demoController.startEvent(root.selectedId, root.selectedDate) }
                Button { text: "Завершить"; enabled: root.selected !== null && root.selected.canComplete; onClicked: demoController.completeEvent(root.selectedId, root.selectedDate) }
                Button { text: "Переоткрыть БД"; onClicked: demoController.reopen() }
            }
            Label { text: demoController.message; color: root.muted; Layout.fillWidth: true; wrapMode: Text.WordWrap }
            Label { text: "Pomodoro • " + demoController.timerMode; color: root.ink; font.pixelSize: 18 }
            Label { text: demoController.timerText; color: root.accent; font.pixelSize: 38 }
            Flow {
                Layout.fillWidth: true; spacing: 8
                Button { text: demoController.timerRunning ? "Пауза" : "Старт"; onClicked: demoController.toggleTimer() }
                Button { text: "Сброс"; onClicked: demoController.resetTimer() }
                Button { text: "Следующая фаза"; enabled: demoController.timerElapsed || demoController.timerMode !== "Работа"; onClicked: demoController.nextPhase() }
            }
            Label {
                text: "Таймер демонстрационный, не привязан к выбранной задаче. Данные удаляются при выходе."
                color: root.muted; wrapMode: Text.WordWrap; Layout.fillWidth: true
            }
        }
    }
}
