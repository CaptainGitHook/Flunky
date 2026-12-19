-- Collects every outgoing link on the page into a nav box, with the home
-- page first. Targets and depth-correct home link come from flunky as the
-- homelink / homelabel metadata.

function Pandoc(doc)
    local home = doc.meta.homelink and pandoc.utils.stringify(doc.meta.homelink)
                 or "index.html"
    local label = doc.meta.homelabel and pandoc.utils.stringify(doc.meta.homelabel)
                  or "index"

    local items = { pandoc.Plain{ pandoc.Link({ pandoc.Str(label) }, home) } }
    local seen = { [home] = true }

    doc:walk {
        Link = function(el)
            local target = el.target
            -- skip in-page anchors and anything off-site
            if target:match("^#") or target:match("://") then return nil end
            if seen[target] then return nil end
            seen[target] = true

            local text = pandoc.utils.stringify(el.content)
            if text == "" then text = target end
            items[#items + 1] = pandoc.Plain{ pandoc.Link({ pandoc.Str(text) }, target) }
            return nil
        end
    }

    local list = {}
    for i, item in ipairs(items) do list[i] = { item } end

    local nav = pandoc.Div({ pandoc.BulletList(list) }, pandoc.Attr("SITE"))
    table.insert(doc.blocks, 1, nav)
    return doc
end
