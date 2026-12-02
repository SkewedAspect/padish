//----------------------------------------------------------------------------------------------------------------------
// Theme Converter
//----------------------------------------------------------------------------------------------------------------------

import { createHash } from 'node:crypto';
import { execFileSync } from 'node:child_process';
import { existsSync, mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { extname, join, resolve } from 'node:path';

const USAGE = `Usage: node scripts/themes/convertTheme.ts [--out <folder>] [theme name...]

Converts the themes listed in scripts/themes/themeSources.json into padish theme files, by default in
resources/themes. Sources are downloaded once into build/themeSources. With names, converts only those themes.`;

const repoFolder = resolve(import.meta.dirname, '..', '..');
const cacheFolder = join(repoFolder, 'build', 'themeSources');

//----------------------------------------------------------------------------------------------------------------------
// Models
//----------------------------------------------------------------------------------------------------------------------

interface Colour
{
    red : number;
    green : number;
    blue : number;
    alpha : number;
}

interface Style
{
    colour ?: Colour;
    bold ?: boolean;
    italic ?: boolean;
}

const editorKeys = [ 'background', 'text', 'caret', 'selection', 'lineNumberBackground', 'lineNumberText' ] as const;
const roleNames = [ 'comment', 'string', 'number', 'keyword', 'type', 'preprocessor', 'operator', 'tag', 'attribute',
    'heading', 'strong', 'emphasis', 'link', 'inserted', 'deleted', 'error' ] as const;

type EditorKey = typeof editorKeys[number];
type RoleName = typeof roleNames[number];

interface Theme
{
    editor : Partial<Record<EditorKey, Colour>>;
    roles : Partial<Record<RoleName, Style>>;
}

interface Source
{
    url : string;

    // A file inside the downloaded archive, for a .vsix.
    member ?: string;
}

interface ThemeEntry
{
    name : string;
    format : 'codemirror' | 'vscode' | 'jetbrains' | 'tomorrow';
    credit : string;
    homepage : string;
    licence : string;
    sources : Source[];

    // codemirror: the theme's class, as in .cm-s-<className>.
    className ?: string;

    // jetbrains: the scheme to convert, and files of extra attributes that belong to a named scheme.
    scheme ?: string;
    fragments ?: Array<Source & { scheme : string }>;
}

//----------------------------------------------------------------------------------------------------------------------
// Colours
//----------------------------------------------------------------------------------------------------------------------

const NAMED_COLOURS : Record<string, string> = {
    aqua: '00ffff', black: '000000', blue: '0000ff', cyan: '00ffff', darkgray: 'a9a9a9', darkgreen: '006400',
    darkgrey: 'a9a9a9', fuchsia: 'ff00ff', gray: '808080', green: '008000', grey: '808080', lightgray: 'd3d3d3',
    lightgrey: 'd3d3d3', lime: '00ff00', magenta: 'ff00ff', maroon: '800000', navy: '000080', olive: '808000',
    orange: 'ffa500', purple: '800080', red: 'ff0000', silver: 'c0c0c0', teal: '008080', white: 'ffffff',
    yellow: 'ffff00',
};

const BORDER_WORDS = [ 'solid', 'dotted', 'dashed', 'double', 'thin', 'medium', 'thick' ];

function parseHexDigits(digits : string) : Colour | undefined
{
    if(!/^[0-9a-f]+$/i.test(digits)) { return undefined; }
    const expanded = digits.length <= 4 ? digits.split('').map((digit) => digit + digit).join('') : digits;
    if(expanded.length !== 6 && expanded.length !== 8) { return undefined; }
    const channel = (offset : number) : number => parseInt(expanded.slice(offset, offset + 2), 16);
    const alpha = expanded.length === 8 ? channel(6) / 255 : 1;
    return { red: channel(0), green: channel(2), blue: channel(4), alpha };
}

// 'none' for a value that means no colour, undefined for one that isn't a colour.
function parseCSSColour(text : string) : Colour | 'none' | undefined
{
    const value = text.trim().toLowerCase();
    if(value === 'transparent' || value === 'none' || value === 'inherit') { return 'none'; }
    if(value.startsWith('#')) { return parseHexDigits(value.slice(1)); }
    const functional = /^rgba?\(([^)]*)\)$/.exec(value);
    if(functional?.[1] !== undefined)
    {
        const parts = functional[1].split(/[\s,/]+/).filter((part) => part !== '');
        const channels = parts.slice(0, 3).map(Number);
        if(channels.length !== 3 || channels.some(Number.isNaN)) { return undefined; }
        return { red: channels[0] ?? 0, green: channels[1] ?? 0, blue: channels[2] ?? 0, alpha: Number(parts[3] ?? 1) };
    }
    const named = NAMED_COLOURS[value];
    return named === undefined ? undefined : parseHexDigits(named);
}

// The colour among a shorthand's words, as in "1px solid #fff". A word that is neither a colour nor a known border
// word stops the conversion, since skipping it could drop a colour.
function findCSSColour(text : string, context : string) : Colour | 'none' | undefined
{
    const words = text.match(/[a-z-]+\([^)]*\)|[^\s]+/gi) ?? [];
    for(const word of words)
    {
        if(/^url\(/i.test(word) || /^[\d.]+(px|em|%)?$/.test(word) || BORDER_WORDS.includes(word.toLowerCase()))
        {
            continue;
        }
        const colour = parseCSSColour(word);
        if(colour === undefined) { throw new Error(`${ context }: "${ word }" isn't a colour this script knows`); }
        return colour;
    }
    return undefined;
}

function blend(colour : Colour, over : Colour) : Colour
{
    const mix = (top : number, bottom : number) : number =>
        Math.round((top * colour.alpha) + (bottom * (1 - colour.alpha)));
    return { red: mix(colour.red, over.red), green: mix(colour.green, over.green), blue: mix(colour.blue, over.blue),
        alpha: 1 };
}

function formatColour(colour : Colour) : string
{
    const channel = (value : number) : string => Math.round(value).toString(16).padStart(2, '0');
    return `#${ channel(colour.red) }${ channel(colour.green) }${ channel(colour.blue) }`;
}

// WCAG's relative luminance and contrast ratio.
function calculateLuminance(colour : Colour) : number
{
    const linear = (value : number) : number =>
    {
        const channel = value / 255;
        return channel <= 0.03928 ? channel / 12.92 : ((channel + 0.055) / 1.055) ** 2.4;
    };
    return 0.2126 * linear(colour.red) + 0.7152 * linear(colour.green) + 0.0722 * linear(colour.blue);
}

function calculateContrast(first : Colour, second : Colour) : number
{
    const lighter = Math.max(calculateLuminance(first), calculateLuminance(second));
    const darker = Math.min(calculateLuminance(first), calculateLuminance(second));
    return (lighter + 0.05) / (darker + 0.05);
}

//----------------------------------------------------------------------------------------------------------------------
// Sources
//----------------------------------------------------------------------------------------------------------------------

async function download(url : string) : Promise<string>
{
    mkdirSync(cacheFolder, { recursive: true });
    const name = createHash('sha256').update(url).digest('hex').slice(0, 16) + extname(new URL(url).pathname);
    const path = join(cacheFolder, name);
    if(!existsSync(path))
    {
        const response = await fetch(url);
        if(!response.ok) { throw new Error(`${ url }: HTTP ${ response.status }`); }
        writeFileSync(path, Buffer.from(await response.arrayBuffer()));
    }
    return path;
}

async function loadSource(source : Source) : Promise<string>
{
    const path = await download(source.url);
    if(source.member === undefined) { return readFileSync(path, 'utf8'); }
    return execFileSync('unzip', [ '-p', path, source.member ], { encoding: 'utf8', maxBuffer: 64 * 1024 * 1024 });
}

//----------------------------------------------------------------------------------------------------------------------
// CodeMirror 5
//----------------------------------------------------------------------------------------------------------------------

interface Declaration
{
    value : string;
    important : boolean;
}

// What each part of the editor gets: "editor", "gutters", "linenumber", "cursor", a selection, or "token:<class>".
type Declarations = Map<string, Map<string, Declaration>>;

const SELECTION_TARGETS = [ 'selectedFocused', 'selected', 'lineSelection' ];

function splitOutsideParentheses(text : string, separator : string) : string[]
{
    const parts : string[] = [];
    let depth = 0;
    let start = 0;
    for(let index = 0; index < text.length; index++)
    {
        const character = text[index];
        if(character === '(') { depth++; }
        else if(character === ')') { depth--; }
        else if(character === separator && depth === 0)
        {
            parts.push(text.slice(start, index));
            start = index + 1;
        }
    }
    parts.push(text.slice(start));
    return parts;
}

// Undefined for a selector that styles nothing padish has. Base rules are the ones without a theme class.
function classifySelector(selector : string, className : string | undefined) : string | undefined
{
    const normalised = selector.replace(/\s*>\s*/g, ' ').replace(/(^|\s)(div|span)(?=[.:])/g, '$1');
    if(normalised.includes('cm-fat-cursor') || normalised.includes('-moz-')) { return undefined; }
    const compounds = normalised.split(' ');
    if(className === undefined)
    {
        if(normalised.includes('.cm-s-')) { return undefined; }
    }
    else
    {
        const themeClass = `.cm-s-${ className }`;
        const firstParts = (compounds[0] ?? '').split(/(?=[.:])/);
        if(!firstParts.includes(themeClass)) { return undefined; }
        const rest = firstParts.filter((part) => part !== themeClass).join('');
        if(rest === '') { compounds.shift(); }
        else { compounds[0] = rest; }
    }
    // The theme class sits on the same element as .CodeMirror, so it alone styles the editor too.
    const last = compounds[compounds.length - 1] ?? '';
    if(compounds.length === 0 || (compounds.length === 1 && last === '.CodeMirror')) { return 'editor'; }
    if(last === '.CodeMirror-gutters') { return 'gutters'; }
    if(last === '.CodeMirror-linenumber') { return 'linenumber'; }
    if(last === '.CodeMirror-cursor') { return 'cursor'; }
    if(last === '.CodeMirror-selected')
    {
        return compounds.some((compound) => compound.includes('.CodeMirror-focused')) ? 'selectedFocused' : 'selected';
    }
    if(last.endsWith('::selection') && compounds.some((compound) => compound.startsWith('.CodeMirror-line')))
    {
        return 'lineSelection';
    }
    const token = /^\.cm-([a-z0-9-]+)$/.exec(last);
    return token?.[1] === undefined ? undefined : `token:${ token[1] }`;
}

// The background shorthand and background-color set the same colour, so they share a key.
function addDeclaration(into : Map<string, Declaration>, property : string, declaration : Declaration) : void
{
    const key = property === 'background-color' ? 'background' : property;
    if(into.get(key)?.important === true && !declaration.important) { return; }
    into.set(key, declaration);
}

// Later declarations win, except over an !important one.
function collectDeclarations(css : string, className : string | undefined) : Declarations
{
    const collected : Declarations = new Map();
    const source = css.replace(/\/\*[\s\S]*?\*\//g, '');
    let position = 0;
    while(position < source.length)
    {
        const open = source.indexOf('{', position);
        if(open < 0) { break; }
        const prelude = source.slice(position, open).trim();
        let depth = 1;
        let close = open + 1;
        while(close < source.length && depth > 0)
        {
            depth += source[close] === '{' ? 1 : source[close] === '}' ? -1 : 0;
            close++;
        }
        position = close;

        // At-rules such as @keyframes hold nested blocks and nothing padish uses.
        if(prelude.startsWith('@')) { continue; }
        const declarations = splitOutsideParentheses(source.slice(open + 1, close - 1), ';');
        for(const selector of prelude.split(','))
        {
            const target = classifySelector(selector.trim().replace(/\s+/g, ' '), className);
            if(target === undefined) { continue; }
            const known = collected.get(target) ?? new Map<string, Declaration>();
            for(const declaration of declarations)
            {
                const colon = declaration.indexOf(':');
                if(colon < 0) { continue; }
                const raw = declaration.slice(colon + 1).trim();
                addDeclaration(known, declaration.slice(0, colon).trim().toLowerCase(),
                    { value: raw.replace(/!important/i, '').trim(), important: /!important/i.test(raw) });
            }
            collected.set(target, known);
        }
    }
    return collected;
}

function buildCodeMirrorTheme(entry : ThemeEntry, baseCSS : string, themeCSS : string) : Theme
{
    const declarations = collectDeclarations(baseCSS, undefined);
    const themeDeclarations = collectDeclarations(themeCSS, entry.className ?? '');

    // The theme's selectors are more specific than codemirror.css's, so any selection it sets replaces the base one.
    if(SELECTION_TARGETS.some((target) => themeDeclarations.has(target)))
    {
        SELECTION_TARGETS.forEach((target) => declarations.delete(target));
    }
    for(const [ target, properties ] of themeDeclarations)
    {
        const known = declarations.get(target) ?? new Map<string, Declaration>();
        for(const [ property, declaration ] of properties) { addDeclaration(known, property, declaration); }
        declarations.set(target, known);
    }

    const colourOf = (target : string, properties : string[]) : Colour | undefined =>
    {
        for(const property of properties)
        {
            const value = declarations.get(target)?.get(property)?.value;
            if(value === undefined) { continue; }
            const colour = findCSSColour(value, `${ entry.name }: ${ target } ${ property }`);
            if(colour !== undefined) { return colour === 'none' ? undefined : colour; }
        }
        return undefined;
    };
    const backgroundProperties = [ 'background' ];
    const theme : Theme = { editor: {}, roles: {} };
    theme.editor.background = colourOf('editor', backgroundProperties);
    theme.editor.text = colourOf('editor', [ 'color' ]);
    theme.editor.caret = colourOf('cursor', [ 'border-left-color', 'border-left', 'border-color', 'border' ]);
    theme.editor.selection = SELECTION_TARGETS.map((target) => colourOf(target, backgroundProperties))
        .find((colour) => colour !== undefined);
    theme.editor.lineNumberBackground = colourOf('gutters', backgroundProperties);
    theme.editor.lineNumberText = colourOf('linenumber', [ 'color' ]);

    // In CodeMirror the base colour is mostly for punctuation, since identifiers have their own class. padish's text
    // covers identifiers and prose too, so a base colour too faint for those gives way to the identifiers' colour.
    const variable = colourOf('token:variable', [ 'color' ]);
    const { text, background } = theme.editor;
    if(text !== undefined && background !== undefined && variable !== undefined
        && calculateContrast(blend(text, background), background) < 3)
    {
        theme.editor.text = variable;
    }

    const roleClasses : Record<RoleName, string[]> = {
        comment: [ 'comment' ], string: [ 'string' ], number: [ 'number' ], keyword: [ 'keyword' ],
        type: [ 'type', 'variable-3' ], preprocessor: [ 'meta' ], operator: [ 'operator' ], tag: [ 'tag' ],
        attribute: [ 'attribute' ], heading: [ 'header' ], strong: [ 'strong' ], emphasis: [ 'em' ],
        link: [ 'link' ], inserted: [ 'positive' ], deleted: [ 'negative' ], error: [ 'error' ],
    };
    for(const role of roleNames)
    {
        for(const tokenClass of roleClasses[role])
        {
            const target = `token:${ tokenClass }`;
            const properties = declarations.get(target);
            if(properties === undefined) { continue; }

            // An error is often a coloured block with light text; its block colour is what marks it.
            const colour = role === 'error'
                ? colourOf(target, backgroundProperties) ?? colourOf(target, [ 'color' ])
                    ?? colourOf(target, [ 'border-bottom', 'border-bottom-color', 'border' ])
                : colourOf(target, [ 'color' ]);
            const style : Style = {};
            if(colour !== undefined) { style.colour = colour; }
            const weight = properties.get('font-weight')?.value;
            if(weight !== undefined) { style.bold = weight === 'bold' || Number(weight) >= 600; }
            const fontStyle = properties.get('font-style')?.value;
            if(fontStyle !== undefined) { style.italic = fontStyle === 'italic'; }
            if(style.colour !== undefined || style.bold === true || style.italic === true)
            {
                theme.roles[role] = style;
                break;
            }
        }
    }
    return theme;
}

//----------------------------------------------------------------------------------------------------------------------
// VS Code
//----------------------------------------------------------------------------------------------------------------------

// VS Code theme files are JSON with comments and trailing commas.
function parseJSONC(text : string) : unknown
{
    let output = '';
    let index = 0;
    while(index < text.length)
    {
        if(text[index] === '"')
        {
            let end = index + 1;
            while(end < text.length && text[end] !== '"') { end += text[end] === '\\' ? 2 : 1; }
            output += text.slice(index, end + 1);
            index = end + 1;
        }
        else if(text.startsWith('//', index))
        {
            const end = text.indexOf('\n', index);
            index = end < 0 ? text.length : end;
        }
        else if(text.startsWith('/*', index))
        {
            const end = text.indexOf('*/', index + 2);
            index = end < 0 ? text.length : end + 2;
        }
        else
        {
            output += text[index];
            index++;
        }
    }
    return JSON.parse(output.replace(/,(\s*[}\]])/g, '$1'));
}

interface TokenRule
{
    selectors : string[];
    foreground ?: string;
    fontStyle ?: string;
}

// Scope stacks, outermost first, as VS Code's grammars give them for a typical token of each role.
const roleScopes : Record<RoleName, string[]> = {
    comment: [ 'source.cpp', 'comment.line.double-slash.cpp' ],
    string: [ 'source.cpp', 'string.quoted.double.cpp' ],
    number: [ 'source.cpp', 'constant.numeric.decimal.cpp' ],
    keyword: [ 'source.cpp', 'keyword.control.cpp' ],
    type: [ 'source.cpp', 'meta.block.class.cpp', 'entity.name.type.class.cpp' ],
    preprocessor: [ 'source.cpp', 'meta.preprocessor.include.cpp', 'keyword.control.directive.include.cpp' ],
    operator: [ 'source.cpp', 'keyword.operator.cpp' ],
    tag: [ 'text.html.basic', 'meta.tag.structure.div.start.html', 'entity.name.tag.html' ],
    attribute: [ 'text.html.basic', 'meta.tag.structure.div.start.html', 'meta.attribute.class.html',
        'entity.other.attribute-name.html' ],
    heading: [ 'text.html.markdown', 'markup.heading.markdown', 'entity.name.section.markdown' ],
    strong: [ 'text.html.markdown', 'markup.bold.markdown' ],
    emphasis: [ 'text.html.markdown', 'markup.italic.markdown' ],
    link: [ 'text.html.markdown', 'meta.link.inline.markdown', 'markup.underline.link.markdown' ],
    inserted: [ 'source.diff', 'markup.inserted.diff' ],
    deleted: [ 'source.diff', 'markup.deleted.diff' ],
    error: [ 'source.cpp', 'invalid.illegal.cpp' ],
};

// TextMate's order: a selector matching a scope nearer the token beats one matching an outer scope, then a longer
// selector beats a shorter one, then a later rule beats an earlier one. Selectors of more than one scope, or with
// exclusions, are skipped.
function resolveScope(rules : TokenRule[], stack : string[], property : 'foreground' | 'fontStyle') : string | undefined
{
    let best : { depth : number; length : number; order : number; value : string } | undefined;
    rules.forEach((rule, order) =>
    {
        const value = rule[property];
        if(value === undefined) { return; }
        for(const selector of rule.selectors)
        {
            if(selector === '' || /[\s(|&,]/.test(selector)) { continue; }
            stack.forEach((scope, depth) =>
            {
                if(scope !== selector && !scope.startsWith(`${ selector }.`)) { return; }
                const length = selector.split('.').length;
                const isBetter = best === undefined || depth > best.depth
                    || (depth === best.depth && length > best.length)
                    || (depth === best.depth && length === best.length && order >= best.order);
                if(isBetter) { best = { depth, length, order, value }; }
            });
        }
    });
    return best?.value;
}

function buildVSCodeTheme(entry : ThemeEntry, json : string) : Theme
{
    const data = parseJSONC(json) as {
        type ?: string;
        colors ?: Record<string, string>;
        tokenColors ?: Array<{ scope ?: string | string[]; settings ?: { foreground ?: string; fontStyle ?: string } }>;
    };
    if(!Array.isArray(data.tokenColors)) { throw new Error(`${ entry.name }: tokenColors isn't a list`); }
    const colours = data.colors ?? {};
    const rules : TokenRule[] = data.tokenColors.map((rule) =>
    {
        const scopes = rule.scope === undefined ? [ '' ]
            : (Array.isArray(rule.scope) ? rule.scope : rule.scope.split(','));
        const tokenRule : TokenRule = { selectors: scopes.map((scope) => scope.trim()) };
        if(rule.settings?.foreground !== undefined) { tokenRule.foreground = rule.settings.foreground; }
        if(rule.settings?.fontStyle !== undefined) { tokenRule.fontStyle = rule.settings.fontStyle; }
        return tokenRule;
    });
    const parse = (value : string | undefined, key : string) : Colour | undefined =>
    {
        if(value === undefined) { return undefined; }
        const colour = parseCSSColour(value);
        if(colour === undefined) { throw new Error(`${ entry.name }: ${ key } "${ value }" isn't a colour`); }
        return colour === 'none' ? undefined : colour;
    };

    // VS Code's own defaults, from its editor colour registry, for colours a theme leaves out.
    const isDark = data.type !== 'light';
    const scopelessForeground = rules.find((rule) => rule.selectors.includes(''))?.foreground;
    const theme : Theme = { editor: {}, roles: {} };
    theme.editor.background = parse(colours['editor.background'] ?? (isDark ? '#1e1e1e' : '#ffffff'), 'background');
    theme.editor.text = parse(colours['editor.foreground'] ?? scopelessForeground ?? (isDark ? '#d4d4d4' : '#000000'),
        'foreground');
    theme.editor.caret = parse(colours['editorCursor.foreground'] ?? (isDark ? '#aeafad' : '#000000'), 'cursor');
    theme.editor.selection = parse(colours['editor.selectionBackground'] ?? (isDark ? '#264f78' : '#add6ff'),
        'selection');
    theme.editor.lineNumberBackground = parse(colours['editorGutter.background'], 'gutter') ?? theme.editor.background;
    theme.editor.lineNumberText = parse(colours['editorLineNumber.foreground'] ?? (isDark ? '#858585' : '#237893'),
        'line numbers');

    for(const role of roleNames)
    {
        const style : Style = {};
        const colour = parse(resolveScope(rules, roleScopes[role], 'foreground'), role);
        if(colour !== undefined) { style.colour = colour; }
        const fontStyle = resolveScope(rules, roleScopes[role], 'fontStyle');
        if(fontStyle !== undefined)
        {
            style.bold = fontStyle.includes('bold');
            style.italic = fontStyle.includes('italic');
        }
        if(style.colour !== undefined || style.bold === true || style.italic === true) { theme.roles[role] = style; }
    }
    return theme;
}

//----------------------------------------------------------------------------------------------------------------------
// JetBrains
//----------------------------------------------------------------------------------------------------------------------

interface XMLElement
{
    name : string;
    attributes : Map<string, string>;
    children : XMLElement[];
}

// Enough XML for colour schemes: elements and attributes, no text content.
function parseXML(text : string) : XMLElement
{
    const root : XMLElement = { name: '#document', attributes: new Map(), children: [] };
    const stack : XMLElement[] = [ root ];
    const source = text.replace(/<!--[\s\S]*?-->/g, '').replace(/<\?[\s\S]*?\?>/g, '');
    for(const match of source.matchAll(/<(\/?)([\w:.-]+)((?:\s+[\w:.-]+\s*=\s*(?:"[^"]*"|'[^']*'))*)\s*(\/?)>/g))
    {
        const [ , closing, name, attributeText, selfClosing ] = match;
        const parent = stack[stack.length - 1];
        if(parent === undefined || name === undefined) { throw new Error('unbalanced XML'); }
        if(closing === '/')
        {
            stack.pop();
            continue;
        }
        const element : XMLElement = { name, attributes: new Map(), children: [] };
        for(const attribute of (attributeText ?? '').matchAll(/([\w:.-]+)\s*=\s*(?:"([^"]*)"|'([^']*)')/g))
        {
            const value = (attribute[2] ?? attribute[3] ?? '').replace(/&quot;/g, '"').replace(/&lt;/g, '<')
                .replace(/&gt;/g, '>').replace(/&amp;/g, '&');
            element.attributes.set(attribute[1] ?? '', value);
        }
        parent.children.push(element);
        if(selfClosing !== '/') { stack.push(element); }
    }
    return root;
}

// An option present without a value is null: it unsets what a parent scheme gives.
interface SchemeAttribute
{
    base ?: string;
    values : Map<string, string | null>;
}

interface Scheme
{
    parent ?: string;
    colours : Map<string, string | null>;
    attributes : Map<string, SchemeAttribute>;
}

function parseAttributeOptions(element : XMLElement, into : Map<string, SchemeAttribute>) : void
{
    for(const option of element.children.filter((child) => child.name === 'option'))
    {
        const name = option.attributes.get('name');
        if(name === undefined) { continue; }
        const attribute : SchemeAttribute = { values: new Map() };
        const base = option.attributes.get('baseAttributes');
        if(base !== undefined) { attribute.base = base; }
        const value = option.children.find((child) => child.name === 'value');
        for(const property of value?.children ?? [])
        {
            const propertyName = property.attributes.get('name');
            if(propertyName !== undefined)
            {
                attribute.values.set(propertyName, property.attributes.get('value') ?? null);
            }
        }
        into.set(name, attribute);
    }
}

function parseSchemes(documents : string[]) : Map<string, Scheme>
{
    const schemes = new Map<string, Scheme>();
    const visit = (element : XMLElement) : void =>
    {
        if(element.name !== 'scheme')
        {
            element.children.forEach(visit);
            return;
        }
        const scheme : Scheme = { colours: new Map(), attributes: new Map() };
        const parent = element.attributes.get('parent_scheme');
        if(parent !== undefined) { scheme.parent = parent; }
        for(const child of element.children)
        {
            if(child.name === 'attributes') { parseAttributeOptions(child, scheme.attributes); }
            if(child.name !== 'colors') { continue; }
            for(const option of child.children)
            {
                const key = option.attributes.get('name');
                if(key !== undefined) { scheme.colours.set(key, option.attributes.get('value') ?? null); }
            }
        }
        schemes.set(element.attributes.get('name') ?? '', scheme);
    };
    documents.forEach((document) => visit(parseXML(document)));
    return schemes;
}

// JetBrains writes colours as hexadecimal numbers, so "80" is #000080; eight digits carry alpha last.
function parseJetBrainsColour(value : string | null | undefined) : Colour | undefined
{
    if(value === null || value === undefined || value === '') { return undefined; }
    return parseHexDigits(value.length > 6 ? value.padStart(8, '0') : value.padStart(6, '0'));
}

function buildJetBrainsTheme(entry : ThemeEntry, documents : string[],
    fragments : Array<{ scheme : string; text : string }>) : Theme
{
    const schemes = parseSchemes(documents);
    for(const fragment of fragments)
    {
        const scheme = schemes.get(fragment.scheme);
        const list = parseXML(fragment.text).children.find((child) => child.name === 'list');
        if(scheme === undefined || list === undefined) { throw new Error(`${ entry.name }: no ${ fragment.scheme }`); }
        parseAttributeOptions(list, scheme.attributes);
    }
    const start = entry.scheme ?? entry.name;
    const chain : Scheme[] = [];
    for(let scheme = schemes.get(start); scheme !== undefined;
        scheme = scheme.parent === undefined ? undefined : schemes.get(scheme.parent))
    {
        chain.push(scheme);
    }
    if(chain.length === 0) { throw new Error(`${ entry.name }: no scheme ${ start }`); }

    const colourOption = (key : string) : Colour | undefined =>
    {
        const scheme = chain.find((candidate) => candidate.colours.has(key));
        return parseJetBrainsColour(scheme?.colours.get(key));
    };

    // An attribute a scheme defines replaces its parent's whole; baseAttributes puts another attribute underneath.
    const attribute = (key : string, depth = 0) : Map<string, string | null> | undefined =>
    {
        if(depth > 20) { throw new Error(`${ entry.name }: baseAttributes loop at ${ key }`); }
        const found = chain.map((scheme) => scheme.attributes.get(key)).find((candidate) => candidate !== undefined);
        if(found === undefined) { return undefined; }
        const merged = new Map(found.base === undefined ? [] : attribute(found.base, depth + 1) ?? []);
        for(const [ name, value ] of found.values) { merged.set(name, value); }
        return merged;
    };
    const firstStyle = (keys : string[], properties = [ 'FOREGROUND' ]) : Style | undefined =>
    {
        for(const key of keys)
        {
            const options = attribute(key);
            for(const property of options === undefined ? [] : properties)
            {
                const colour = parseJetBrainsColour(options?.get(property));
                if(colour === undefined) { continue; }
                const fontType = Number(options?.get('FONT_TYPE') ?? 0);
                return { colour, bold: (fontType & 1) !== 0, italic: (fontType & 2) !== 0 };
            }
        }
        return undefined;
    };

    // The Default scheme leaves TEXT to code, which draws black on white.
    const text = attribute('TEXT');
    const theme : Theme = { editor: {}, roles: {} };
    theme.editor.background = parseJetBrainsColour(text?.get('BACKGROUND') ?? 'ffffff');
    theme.editor.text = parseJetBrainsColour(text?.get('FOREGROUND') ?? '000000');
    theme.editor.caret = colourOption('CARET_COLOR');
    theme.editor.selection = colourOption('SELECTION_BACKGROUND');
    theme.editor.lineNumberBackground = colourOption('GUTTER_BACKGROUND') ?? theme.editor.background;
    theme.editor.lineNumberText = colourOption('LINE_NUMBERS_COLOR');

    const roleKeys : Partial<Record<RoleName, string[]>> = {
        comment: [ 'DEFAULT_LINE_COMMENT', 'DEFAULT_BLOCK_COMMENT' ],
        string: [ 'DEFAULT_STRING' ],
        number: [ 'DEFAULT_NUMBER' ],
        keyword: [ 'DEFAULT_KEYWORD' ],
        type: [ 'DEFAULT_CLASS_NAME', 'DEFAULT_IDENTIFIER' ],
        preprocessor: [ 'DEFAULT_METADATA' ],
        operator: [ 'DEFAULT_OPERATION_SIGN' ],
        tag: [ 'HTML_TAG_NAME', 'XML_TAG_NAME', 'DEFAULT_TAG', 'DEFAULT_KEYWORD' ],
        attribute: [ 'HTML_ATTRIBUTE_NAME', 'XML_ATTRIBUTE_NAME', 'DEFAULT_ATTRIBUTE' ],
        heading: [ 'MARKDOWN_HEADER_LEVEL_1', 'MARKDOWN_HEADER_BOLD', 'MARKDOWN_HEADER' ],
        strong: [ 'MARKDOWN_BOLD' ],
        emphasis: [ 'MARKDOWN_ITALIC' ],
        link: [ 'MARKDOWN_EXPLICIT_LINK', 'HYPERLINK_ATTRIBUTES' ],
    };
    for(const role of roleNames)
    {
        const style = firstStyle(roleKeys[role] ?? []);
        if(style !== undefined) { theme.roles[role] = style; }
    }

    // JetBrains has no colours for the text of a diff, so these are its colours for added and deleted files.
    const added = colourOption('FILESTATUS_ADDED');
    const deleted = colourOption('FILESTATUS_DELETED');
    if(added !== undefined) { theme.roles.inserted = { colour: added }; }
    if(deleted !== undefined) { theme.roles.deleted = { colour: deleted }; }
    const error = firstStyle([ 'BAD_CHARACTER' ], [ 'FOREGROUND', 'EFFECT_COLOR' ])
        ?? firstStyle([ 'ERRORS_ATTRIBUTES' ], [ 'EFFECT_COLOR' ]);
    if(error?.colour !== undefined) { theme.roles.error = { colour: error.colour }; }
    return theme;
}

//----------------------------------------------------------------------------------------------------------------------
// Tomorrow
//----------------------------------------------------------------------------------------------------------------------

// A palette from one of Chris Kempson's vim files, in the roles padish's Tomorrow Night gives the same colours.
function buildTomorrowTheme(entry : ThemeEntry, vim : string) : Theme
{
    const palette = new Map<string, Colour>();
    for(const match of vim.matchAll(/^let s:(\w+) = "([0-9a-fA-F]{6})"/gm))
    {
        const colour = parseHexDigits(match[2] ?? '');
        if(match[1] !== undefined && colour !== undefined) { palette.set(match[1], colour); }
    }
    const take = (name : string) : Colour =>
    {
        const colour = palette.get(name);
        if(colour === undefined) { throw new Error(`${ entry.name }: the palette has no ${ name }`); }
        return colour;
    };
    return {
        editor: {
            background: take('background'), text: take('foreground'), selection: take('selection'),
            lineNumberBackground: take('background'), lineNumberText: take('selection'),
        },
        roles: {
            comment: { colour: take('comment') },
            string: { colour: take('green') },
            number: { colour: take('orange') },
            keyword: { colour: take('orange') },
            type: { colour: take('blue') },
            preprocessor: { colour: take('purple') },
            operator: { colour: take('aqua') },
            tag: { colour: take('red') },
            attribute: { colour: take('red') },
            heading: { colour: take('comment') },
            inserted: { colour: take('green') },
            deleted: { colour: take('red') },
            error: { colour: take('red') },
        },
    };
}

//----------------------------------------------------------------------------------------------------------------------
// Output
//----------------------------------------------------------------------------------------------------------------------

// A theme with no background or text would take the system's, which may be the wrong way round for its colours.
function formatTheme(entry : ThemeEntry, theme : Theme) : string
{
    const background = theme.editor.background;
    if(background === undefined || theme.editor.text === undefined)
    {
        throw new Error(`${ entry.name }: the source gives no ${ background === undefined ? 'background' : 'text' }`);
    }
    const opaque = (colour : Colour) : string => formatColour(colour.alpha < 1 ? blend(colour, background) : colour);
    const lines = [
        `; ${ entry.name }, ${ entry.credit }: ${ entry.homepage }`,
        `; ${ entry.licence } licence, see THIRD_PARTY_NOTICES.md. Written by scripts/themes/convertTheme.ts.`,
        '',
        '[theme]',
        `appearance = ${ findAppearance(background) }`,
        '',
        '[editor]',
    ];
    for(const key of editorKeys)
    {
        const colour = theme.editor[key];
        if(colour !== undefined) { lines.push(`${ key } = ${ opaque(colour) }`); }
    }
    // padish always shows strong text bold and emphasis italic, and squiggles errors.
    lines.push('', '[roles]');
    for(const role of roleNames)
    {
        const style = theme.roles[role];
        const words = style?.colour === undefined ? [] : [ opaque(style.colour) ];
        if(style?.bold === true && role !== 'strong') { words.push('bold'); }
        if(style?.italic === true && role !== 'emphasis') { words.push('italic'); }
        if(role === 'error') { words.push('squiggle'); }
        if(words.length > 0) { lines.push(`${ role } = ${ words.join(' ') }`); }
    }
    return `${ lines.join('\n') }\n`;
}

// Some sources give a role a colour that only works with a background padish can't draw, such as white error text
// on a red block. Such a role is left out, so it takes the text colour.
function removeInvisibleRoles(theme : Theme) : RoleName[]
{
    const background = theme.editor.background ?? { red: 255, green: 255, blue: 255, alpha: 1 };
    const invisible = roleNames.filter((role) =>
    {
        const colour = theme.roles[role]?.colour;
        return colour !== undefined && calculateContrast(blend(colour, background), background) < 1.3;
    });
    invisible.forEach((role) => delete theme.roles[role]);
    return invisible;
}

// A background is dark when white text has more contrast against it than black text.
function findAppearance(background : Colour) : 'dark' | 'light'
{
    const white = { red: 255, green: 255, blue: 255, alpha: 1 };
    const black = { red: 0, green: 0, blue: 0, alpha: 1 };
    return calculateContrast(white, background) > calculateContrast(black, background) ? 'dark' : 'light';
}

// Whether the background is dark, the roles the source doesn't set, and the ones hard to read on the background.
function describeTheme(theme : Theme, removed : RoleName[]) : string
{
    const background = theme.editor.background ?? { red: 255, green: 255, blue: 255, alpha: 1 };
    const faint = roleNames.filter((role) =>
    {
        const colour = theme.roles[role]?.colour;
        return colour !== undefined && calculateContrast(blend(colour, background), background) < 1.8;
    });
    const missing = roleNames.filter((role) => theme.roles[role] === undefined && !removed.includes(role));
    const parts : string[] = [ findAppearance(background) ];
    if(missing.length > 0) { parts.push(`not set: ${ missing.join(', ') }`); }
    if(removed.length > 0) { parts.push(`left out as invisible: ${ removed.join(', ') }`); }
    if(faint.length > 0) { parts.push(`faint: ${ faint.join(', ') }`); }
    return parts.join('; ');
}

//----------------------------------------------------------------------------------------------------------------------
// Main
//----------------------------------------------------------------------------------------------------------------------

async function buildTheme(entry : ThemeEntry) : Promise<Theme>
{
    const texts = await Promise.all(entry.sources.map(loadSource));
    switch(entry.format)
    {
        case 'codemirror':
            return buildCodeMirrorTheme(entry, texts[0] ?? '', texts[1] ?? '');
        case 'vscode':
            return buildVSCodeTheme(entry, texts[0] ?? '');
        case 'jetbrains':
        {
            const fragments = await Promise.all((entry.fragments ?? []).map(async (fragment) =>
                ({ scheme: fragment.scheme, text: await loadSource(fragment) })));
            return buildJetBrainsTheme(entry, texts, fragments);
        }
        case 'tomorrow':
            return buildTomorrowTheme(entry, texts[0] ?? '');
    }
}

async function main() : Promise<void>
{
    let outFolder = join(repoFolder, 'resources', 'themes');
    const names : string[] = [];
    const args = process.argv.slice(2);
    for(let index = 0; index < args.length; index++)
    {
        const arg = args[index] ?? '';
        if(arg === '--help' || arg === '-h')
        {
            console.log(USAGE);
            return;
        }
        if(arg === '--out')
        {
            index++;
            outFolder = resolve(args[index] ?? '.');
        }
        else { names.push(arg); }
    }

    const entries = JSON.parse(readFileSync(join(repoFolder, 'scripts', 'themes', 'themeSources.json'), 'utf8')) as
        ThemeEntry[];
    const unknown = names.filter((name) => !entries.some((entry) => entry.name === name));
    if(unknown.length > 0) { throw new Error(`no source for ${ unknown.join(', ') }`); }

    mkdirSync(outFolder, { recursive: true });
    for(const entry of names.length === 0 ? entries : entries.filter((candidate) => names.includes(candidate.name)))
    {
        const theme = await buildTheme(entry);
        const removed = removeInvisibleRoles(theme);
        writeFileSync(join(outFolder, `${ entry.name }.ini`), formatTheme(entry, theme));
        console.log(`${ entry.name }: ${ describeTheme(theme, removed) }`);
    }
}

await main();

//----------------------------------------------------------------------------------------------------------------------
