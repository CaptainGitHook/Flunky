# F L U N K Y

Not ready for use yet.
A minimalistic static website framework in c.

There is no good reason to use it yet.


## Configuration

Configurable via

```
# .flunky.yaml
sitetitle: My Project
author: Ogo
lang: en
```

If you want a custom 404 page, just put a page called 404.md in with the following frontmatter:
```
base: /content/
```

## WARNING
- sometimes, the last link gets mumbojumboed
- further bugs: look at comment in main.c
    + this is fixed now!
- BUT: If link name is longer than 4096 link gets corrupted silently. Make this an error!

## TODO Current
- Make bomb recommended template with nice dir structure
- Support creating templates that respect special names (such as header, footer,...)
- Respect pandocs include after and include before?
### Bugs to be fixed
- Embedding markdown files into other pages keeps the flat image locations, but the images are stored in a flat folder, so they will 404.

## Req. Features

- md-Features:
    - Paragraphs
    - Headers
    - Blockquotes (>)
    - Code in backticks, <> or ampersand
    - Lists, ordered and unordered
    - *this*, _this_ **and** __this__
    - inline and reference style links
    - images
    - grid tables?
    - obsidian style: [[wiki links]], ![[embeds]] and #tags
- Link .md files
    - also
- include files in each other with ![[]]
    - Avoid circular inclusions!!
- Allow yaml header
- Flunkyuse file with all files that go online/Flunkyignore

## Cool features

- RSS feed generation?

## Architecture

[Preprocess] ──→ metadata: title and template (optional), maybe specifier within template?
     ↓
<!-- [Markdown Parser] without filling in embeds -->
<!--      ↓ -->
<!-- [Link Resolver] check circular embeds -->
<!-- [Embed Expander] -->
     ↓
[Template Renderer]
     ↓
[Pandoc]
     ↓
[Write to file]

### TODO in preprocesser

Links: 
- HTML-ify the whitespaces etc.
- Respect block identifiers: ^37006f


### CHANGES
- template is now a folder with template.html in it. all other files get copied as well
    -> folder structure is respected though


### How to run
