.pragma library

// Local time of an ISO time: "14:05" today, "Mon 24.11. 14:05" this year,
// else "24.11.2025".
function when(iso) {
    if (!iso) return ""
    var d = new Date(iso)
    if (isNaN(d.getTime())) return iso.substring(0, 16).replace("T", " ")
    var now = new Date()
    if (d.toDateString() === now.toDateString()) return Qt.formatTime(d, "hh:mm")
    return Qt.formatDateTime(d, d.getFullYear() === now.getFullYear() ? "ddd dd.MM. hh:mm" : "dd.MM.yyyy")
}

// Code session status in words ("" when there is nothing to say).
function statusText(status) {
    if (status === "running") return qsTr("working")
    if (status === "requires_action") return qsTr("needs input")
    if (status === "failed" || status === "error") return qsTr("failed")
    return ""
}

// Second line of a list row: marker, status, time joined by " · ".
function subtitle(marker, status, iso) {
    var parts = []
    if (marker !== "") parts.push(marker)
    if (status !== "") parts.push(status)
    var t = when(iso)
    if (t !== "") parts.push(t)
    return parts.join(" · ")
}

// When a usage limit resets.
function resetText(iso) {
    if (!iso) return ""
    var d = new Date(iso)
    if (isNaN(d.getTime())) return ""
    var mins = Math.round((d.getTime() - Date.now()) / 60000)
    var at = Qt.formatDateTime(d, "ddd hh:mm")
    if (mins <= 0) return qsTr("Resets now")
    if (mins < 60) return qsTr("Resets in %1 min (%2)").arg(mins).arg(at)
    if (mins < 48 * 60) return qsTr("Resets in %1 h %2 min (%3)").arg(Math.floor(mins / 60)).arg(mins % 60).arg(at)
    return qsTr("Resets %1").arg(at)
}
