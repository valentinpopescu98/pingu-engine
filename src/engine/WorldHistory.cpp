#include "World.h"
#include <algorithm>

void World::Release(const HistoryEntry& entry)
{
    if (!entry.deleted || entry.generation != parser.generation) return;
    auto first = std::find_if(entry.before.begin(), entry.before.end(),
        [&](const auto& n) { return n.id == entry.id; });
    for (size_t i = 0; i < entry.removed; ++i)
    {
        const auto& n = first[i];
        auto& m = (n.light ? modelLights : n.renderer ? modelObjects : parser.groups).at(n.slot);
        m.alive = true;
        m.Retire();
    }
}

void World::ClearHistory(History& entries)
{
    for (const auto& entry : entries) Release(entry);
    entries.clear();
}

void World::Record(HistoryEntry entry)
{
    ClearHistory(future);
    // One drag is one undo step. Releasing the widget or saving ends the gesture.
    if (!entry.widget || history.empty() || history.back().widget != entry.widget ||
        history.back().id != entry.id)
    {
        if (history.size() >= 64)
        {
            Release(history.front());
            history.pop_front();
        }
        history.push_back(std::move(entry));
    }
    else if (SceneStore::Same(history.back().before.front(), *parser.Find(entry.id)))
        history.pop_back();
    project.scene.Changed(parser);
}

bool World::Edit(const SceneEdit& edit, unsigned widget)
{
    const auto* node = parser.Find(edit.id);
    if (!node || edit.generation != parser.generation)
    {
        hierarchy.error = "Scene changed. Try again.";
        return false;
    }
    HistoryEntry entry;
    entry.id = edit.id;
    entry.generation = edit.generation;
    entry.deleted = edit.kind == SceneEdit::Kind::Delete;
    const bool structural = entry.deleted || edit.kind == SceneEdit::Kind::Move;
    if (structural) entry.before = parser.nodes;
    else entry.before.push_back(*node);
    if (edit.kind == SceneEdit::Kind::Inspect) entry.widget = widget;
    if (entry.deleted)
    {
        entry.removed = parser.BranchSize(*node);
        entry.attachments = parser.attachments;
    }
    const auto count = scripts.Count();
    CaptureFrame();
    if (!parser.Apply(edit, modelLights, modelObjects, scripts, frame, hierarchy.error,
                      &project.files, true)) return false;
    if (!structural && SceneStore::Same(entry.before.front(), *node)) return true;
    entry.restartScripts = scripts.Count() != count;
    Record(std::move(entry));
    return true;
}

// Both directions capture the inverse before applying a change. Leave the
// source stack intact if an asset cannot be restored.
bool World::Transfer(History& from, History& to)
{
    if (from.empty() || from.back().generation != parser.generation) return false;
    auto& entry = from.back();
    HistoryEntry reverse;
    reverse.id = entry.id;
    reverse.generation = entry.generation;
    CaptureFrame();
    auto apply = [&](const SceneEdit& edit) {
        return parser.Apply(edit, modelLights, modelObjects, scripts, frame, hierarchy.error, &project.files, true);
    };
    if (entry.placed)
    {
        const auto* node = parser.Find(entry.id);
        if (!node) return false;
        reverse.deleted = true;
        reverse.removed = parser.BranchSize(*node);
        reverse.before = parser.nodes;
        reverse.attachments = parser.attachments;
        const auto count = scripts.Count();
        if (!apply({SceneEdit::Kind::Delete, parser.generation, entry.id, {}})) return false;
        reverse.restartScripts = scripts.Count() != count;
        hierarchy.Reveal("");
    }
    else
    {
        auto restore = [&](const GameObject& n) {
            auto& m = (n.light ? modelLights : n.renderer ? modelObjects : parser.groups).at(n.slot);
            m.alive = true;
            m.visible = n.visible;
            m.position = glm::vec3(n.world[3]);
            m.rotation = n.local.rotation;
            m.scale = n.local.scale;
            if (n.light) m.color = n.light->color;
            if (n.light && n.renderer) m.markerTint = n.renderer->tint;
            if (!n.light && n.renderer) m.color = n.renderer->tint.value_or(glm::vec3(1));
        };
        if (entry.deleted || entry.before.size() > 1)
        {
            if (entry.deleted) reverse.placed = true;
            else reverse.before = parser.nodes;
            // Keep simulation state on surviving slots while restoring preorder links.
            for (auto& old : entry.before)
            {
                const auto* live = parser.Find(old.id);
                if (!live || old.id == entry.id) restore(old);
                else
                {
                    old.world = live->world;
                    old.local = live->local;
                }
            }
            parser.nodes = std::move(entry.before);
            if (entry.deleted) parser.attachments = std::move(entry.attachments);
            parser.IndexBranches(modelObjects);
        }
        else
        {
            const auto& old = entry.before.front();
            const auto* live = parser.Find(entry.id);
            if (!live) return false;
            reverse.before.push_back(*live);
            if (old.renderer && live->renderer)
            {
                SceneEdit inverse{SceneEdit::Kind::Inspect, parser.generation, entry.id, {}};
                auto& change = inverse.changes;
                if (old.renderer->geometryAsset != live->renderer->geometryAsset)
                {
                    change.assetKind = AssetKind::Geometry;
                    change.assetPath = old.renderer->geometryAsset;
                }
                else for (size_t i = 0; i < MapCount; ++i)
                {
                    if (old.renderer->images[i] == live->renderer->images[i]) continue;
                    change.assetKind = AssetKind::Image;
                    change.slot = static_cast<MapSlot>(i);
                    change.assetPath = old.renderer->images[i];
                    break;
                }
                if (change.assetKind != AssetKind::Other && !apply(inverse)) return false;
            }
            restore(old);
            parser.nodes.at(live - parser.nodes.data()) = old;
        }
        parser.Sync(modelLights, modelObjects);
        if (entry.restartScripts)
        {
            CaptureFrame();
            ScriptControl(ScriptingSystem::Command::Reload);
            ApplyFrame();
        }
        hierarchy.Reveal(entry.id);
    }
    to.push_back(std::move(reverse));
    from.pop_back();
    project.scene.Changed(parser);
    return true;
}
