pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls

Label {
    id: label
    required property string body
    required property var links
    property bool english: false
    signal optionSetRequested(string setId)
    wrapMode: Text.Wrap
    textFormat: Text.StyledText
    linkColor: "#315b83"
    function escapeText(value) {
        return value.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;").replace(/\n/g, "<br>")
    }
    text: {
        const spans = []
        for (const link of links) {
            const phrase = english ? link.sourceText : link.text
            if (!phrase || !link.optionSet) continue
            let start = body.indexOf(phrase)
            while (start >= 0 && /[A-Za-zÀ-ÿ0-9]/.test(body.charAt(start + phrase.length)))
                start = body.indexOf(phrase, start + phrase.length)
            if (start >= 0) spans.push({start, phrase, setId: link.optionSet})
        }
        let result = ""
        let end = 0
        for (const span of spans.sort((a, b) => a.start - b.start)) {
            if (span.start < end) continue
            result += escapeText(body.slice(end, span.start)) + '<a href="option:' + encodeURIComponent(span.setId)
                      + '">' + escapeText(span.phrase) + '</a>'
            end = span.start + span.phrase.length
        }
        return result + escapeText(body.slice(end))
    }
    onLinkActivated: link => {
        if (link.startsWith("option:")) optionSetRequested(decodeURIComponent(link.slice(7)))
    }
    HoverHandler { cursorShape: label.hoveredLink ? Qt.PointingHandCursor : Qt.ArrowCursor }
}
