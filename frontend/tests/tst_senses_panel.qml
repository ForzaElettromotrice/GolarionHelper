import QtQuick
import QtTest
import Golarion.Sheet

TestCase {
    id: testCase
    name: "SensesPanel"
    when: windowShown
    Component { id: component; SensesPanel { width: 300 } }
    function test_sourcesAndConditions() {
        const panel = createTemporaryObject(component, testCase, {senses: []});
        verify(!panel.visible);
        panel.senses = [{sense: "tremorsense", grants: [
            {id: "stone", source: "Razza", rangeUnits: 6, condition: "Solo sulla pietra"},
            {id: "item", source: "Anello", rangeUnits: 4}]}];
        compare(findChild(panel, "senseGrant_stone").text, "Razza · 9,0 m · Solo sulla pietra");
        compare(findChild(panel, "senseGrant_item").text, "Anello · 6,0 m");
        panel.senses = [];
        verify(!panel.visible);
    }
}
