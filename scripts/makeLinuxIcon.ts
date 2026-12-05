//----------------------------------------------------------------------------------------------------------------------
// Linux Icon
//
// Renders resources/padish.svg into resources/linux/padish.png, the icon the AppImage carries. Needs Inkscape.
//----------------------------------------------------------------------------------------------------------------------

import { execFileSync } from 'node:child_process';
import { mkdirSync } from 'node:fs';
import { join, resolve } from 'node:path';

const repoFolder = resolve(import.meta.dirname, '..');
const iconFolder = join(repoFolder, 'resources', 'linux');
const SIZE = '512';

mkdirSync(iconFolder, { recursive: true });
execFileSync('inkscape', [ join(repoFolder, 'resources', 'padish.svg'), '--export-type=png',
    '--export-png-color-mode=RGBA_8', `--export-filename=${ join(iconFolder, 'padish.png') }`, '-w', SIZE, '-h', SIZE ],
{ stdio: 'inherit' });

//----------------------------------------------------------------------------------------------------------------------
