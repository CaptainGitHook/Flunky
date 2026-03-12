local pandoc = require("pandoc")

function Pandoc(doc)
    local new_blocks = {}
    local section = nil
    for i, blk in ipairs(doc.blocks) do
        if blk.t == "Header" and blk.level == 1 then
            -- If we already have a section, push it
            if section then
                table.insert(new_blocks, section)
            end
            -- Start new section with this header
            section = pandoc.Div({blk}, pandoc.Attr("section1", {"section"}))
        else
            -- Add content to current section if exists, else push directly
            if section then
                table.insert(section.content, blk)
            else
                table.insert(new_blocks, blk)
            end
        end
    end

    -- Push the last section
    if section then
        table.insert(new_blocks, section)
    end

    doc.blocks = new_blocks

    return doc
end

