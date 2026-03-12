function Meta(meta)
    if meta.title and meta._pandoc and meta._pandoc.meta and meta._pandoc.meta.title then
        meta.title = meta._pandoc.meta.title
    end
    if meta.template and meta._pandoc and meta._pandoc.meta and meta._pandoc.meta.template then
        meta.template = meta._pandoc.meta.template
    end
    return meta
end
