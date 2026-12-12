# F L U N K Y

Not ready for use yet.
A minimalistic static website framework in c.

There is no good reason to use it yet.

## WARNING
- sometimes, the last link gets mumbojumboed
- further bugs: look at comment in main.c
    + this is fixed now!
- BUT: If link name is longer than 4096 link gets corrupted silently. Make this an error!

## TODO Current
- Support nested links! so that images can link as well
- Make bomb recommended template with nice dir structure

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
