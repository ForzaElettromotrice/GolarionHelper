#pragma once

#include "golarion/view/modifier_set_view.hpp"
#include <QVariantMap>

inline QVariantMap modifierSnapshot(const golarion::ModifierSetView &set)
{
    QVariantList modifiers;
    for (const auto &entry : set.modifiers)
        modifiers.push_back(QVariantMap{{"type", static_cast<int>(entry.type)},
            {"source", QString::fromStdString(entry.source)}, {"condition", entry.condition ? QVariant{QString::fromStdString(*entry.condition)} : QVariant{}},
            {"bonusType", entry.bonusType ? QVariant{static_cast<int>(*entry.bonusType)} : QVariant{}},
            {"excludedBy", entry.excludedBy ? QString::fromStdString(*entry.excludedBy) : QString{}},
            {"resolvedValue", entry.resolvedValue}, {"active", entry.active}});
    QVariantList conditionalTotals;
    for (const auto &entry : set.conditionalTotals)
        conditionalTotals.push_back(QVariantMap{{"condition", QString::fromStdString(entry.condition)}, {"value", entry.value}});
    return {{"total", set.total}, {"modifiers", modifiers}, {"conditionalTotals", conditionalTotals}};
}
