-- Use the note's own YAML title when it has one, otherwise fall back to the
-- filename that flunky passes in as `fallbacktitle`.

function Meta(meta)
    if not meta.title and meta.fallbacktitle then
        meta.title = meta.fallbacktitle
    end
    if not meta.template and meta.fallbacktemplate then
        meta.template = meta.fallbacktemplate
    end
    return meta
end
