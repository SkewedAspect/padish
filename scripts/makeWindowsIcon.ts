//----------------------------------------------------------------------------------------------------------------------
// Windows Icon
//
// Renders resources/padish.svg into resources/windows/padish.ico with Inkscape. Sizes up to 48 px are stored as 32-bit
// bitmaps, the only kind Windows XP reads; larger sizes are stored as PNG, which Windows Vista and later read.
//----------------------------------------------------------------------------------------------------------------------

import { execFileSync } from 'node:child_process';
import { mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join, resolve } from 'node:path';
import { inflateSync } from 'node:zlib';

const repoFolder = resolve(import.meta.dirname, '..');
const sourceFile = join(repoFolder, 'resources', 'padish.svg');
const iconFile = join(repoFolder, 'resources', 'windows', 'padish.ico');

// Windows picks among these by the size it draws at: 16 to 48 at 100% to 300% scaling in lists and title bars, the
// larger ones for Explorer's big icon views.
const BITMAP_SIZES = [ 16, 20, 24, 32, 40, 48 ];
const PNG_SIZES = [ 64, 96, 128, 256 ];

const pngSignature = Buffer.from([ 0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a ]);

//----------------------------------------------------------------------------------------------------------------------
// PNG
//----------------------------------------------------------------------------------------------------------------------

interface Image
{
    size : number;
    rgba : Buffer;
}

function paeth(left : number, up : number, upLeft : number) : number
{
    const estimate = left + up - upLeft;
    const toLeft = Math.abs(estimate - left);
    const toUp = Math.abs(estimate - up);
    const toUpLeft = Math.abs(estimate - upLeft);

    if(toLeft <= toUp && toLeft <= toUpLeft) { return left; }
    return toUp <= toUpLeft ? up : upLeft;
}

// Only what Inkscape writes when asked for RGBA_8: 8 bits per channel with alpha, not interlaced.
function decodePNG(png : Buffer, size : number) : Image
{
    if(!png.subarray(0, 8).equals(pngSignature)) { throw new Error('Not a PNG.'); }

    const data : Buffer[] = [];
    for(let offset = 8; offset < png.length;)
    {
        const length = png.readUInt32BE(offset);
        const type = png.toString('latin1', offset + 4, offset + 8);
        const body = png.subarray(offset + 8, offset + 8 + length);

        if(type === 'IHDR')
        {
            const width = body.readUInt32BE(0);
            const height = body.readUInt32BE(4);
            const [ bitDepth, colourType, , , interlace ] = body.subarray(8, 13);
            if(width !== size || height !== size)
            {
                throw new Error(`Inkscape rendered ${ width }x${ height }, not ${ size }.`);
            }
            if(bitDepth !== 8 || colourType !== 6 || interlace !== 0)
            {
                throw new Error(`Unexpected PNG format: depth ${ bitDepth }, colour type ${ colourType }.`);
            }
        }
        else if(type === 'IDAT')
        {
            data.push(body);
        }
        offset += 12 + length;
    }

    const filtered = inflateSync(Buffer.concat(data));
    const stride = size * 4;
    const rgba = Buffer.alloc(stride * size);
    for(let row = 0; row < size; row++)
    {
        const filter = filtered[row * (stride + 1)];
        const line = filtered.subarray(row * (stride + 1) + 1, (row + 1) * (stride + 1));
        for(let index = 0; index < stride; index++)
        {
            const left = index >= 4 ? rgba[row * stride + index - 4] : 0;
            const up = row > 0 ? rgba[(row - 1) * stride + index] : 0;
            const upLeft = index >= 4 && row > 0 ? rgba[(row - 1) * stride + index - 4] : 0;
            const predictions = [ 0, left, up, (left + up) >> 1, paeth(left, up, upLeft) ];

            if(filter > 4) { throw new Error(`Unknown PNG filter ${ filter }.`); }
            rgba[row * stride + index] = (line[index] + predictions[filter]) & 0xff;
        }
    }
    return { size, rgba };
}

function generatePNG(size : number, folder : string) : Buffer
{
    const file = join(folder, `${ size }.png`);
    execFileSync('inkscape', [ sourceFile, '--export-type=png', '--export-png-color-mode=RGBA_8',
        `--export-filename=${ file }`, '-w', String(size), '-h', String(size) ], { stdio: 'ignore' });
    return readFileSync(file);
}

//----------------------------------------------------------------------------------------------------------------------
// ICO
//----------------------------------------------------------------------------------------------------------------------

// A BITMAPINFOHEADER, then the pixels as BGRA from the bottom row up, then the AND mask, one bit per pixel with rows
// padded to 32 bits. The header's height counts both, so it's twice the icon's.
function buildBitmap(image : Image) : Buffer
{
    const { size, rgba } = image;
    const maskStride = Math.ceil(size / 32) * 4;
    const header = Buffer.alloc(40);
    const pixels = Buffer.alloc(size * size * 4);
    const mask = Buffer.alloc(maskStride * size);

    header.writeUInt32LE(40, 0);
    header.writeInt32LE(size, 4);
    header.writeInt32LE(size * 2, 8);
    header.writeUInt16LE(1, 12);
    header.writeUInt16LE(32, 14);
    header.writeUInt32LE(pixels.length + mask.length, 20);

    for(let row = 0; row < size; row++)
    {
        const target = size - 1 - row;
        for(let column = 0; column < size; column++)
        {
            const from = (row * size + column) * 4;
            const to = (target * size + column) * 4;
            pixels[to] = rgba[from + 2];
            pixels[to + 1] = rgba[from + 1];
            pixels[to + 2] = rgba[from];
            pixels[to + 3] = rgba[from + 3];

            // A set bit is transparent, for anything drawing the icon without its alpha.
            if(rgba[from + 3] === 0)
            {
                mask[target * maskStride + (column >> 3)] |= 0x80 >> (column & 7);
            }
        }
    }
    return Buffer.concat([ header, pixels, mask ]);
}

function buildIcon(entries : { size : number; data : Buffer }[]) : Buffer
{
    const directory = Buffer.alloc(6 + entries.length * 16);
    directory.writeUInt16LE(1, 2);
    directory.writeUInt16LE(entries.length, 4);

    let offset = directory.length;
    entries.forEach((entry, index) =>
    {
        const at = 6 + index * 16;

        // A width or height of 256 is written as 0.
        directory.writeUInt8(entry.size % 256, at);
        directory.writeUInt8(entry.size % 256, at + 1);
        directory.writeUInt16LE(1, at + 4);
        directory.writeUInt16LE(32, at + 6);
        directory.writeUInt32LE(entry.data.length, at + 8);
        directory.writeUInt32LE(offset, at + 12);
        offset += entry.data.length;
    });
    return Buffer.concat([ directory, ...entries.map((entry) => entry.data) ]);
}

//----------------------------------------------------------------------------------------------------------------------

const workFolder = mkdtempSync(join(tmpdir(), 'padish-icon-'));
try
{
    const entries = [
        ...BITMAP_SIZES.map((size) => ({ size, data: buildBitmap(decodePNG(generatePNG(size, workFolder), size)) })),
        ...PNG_SIZES.map((size) => ({ size, data: generatePNG(size, workFolder) })),
    ];
    writeFileSync(iconFile, buildIcon(entries));
    console.log(`Wrote ${ iconFile }.`);
}
finally
{
    rmSync(workFolder, { recursive: true, force: true });
}

//----------------------------------------------------------------------------------------------------------------------
