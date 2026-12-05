//----------------------------------------------------------------------------------------------------------------------
// Release Project
//----------------------------------------------------------------------------------------------------------------------

import { mkdirSync, readFileSync, rmSync } from 'node:fs';
import { join, resolve } from 'node:path';

export const repoFolder = resolve(import.meta.dirname, '..', '..', '..');
export const releaseFolder = join(repoFolder, 'build', 'release');
export const stageFolder = join(releaseFolder, 'stage');

export const PACK_ID = 'padish';
export const PACK_TITLE = 'Padish';
export const PACK_AUTHORS = 'Skewed Aspect Studios';

// Every download carries these beside padish itself.
export const LEGAL_FILES = [ 'LICENSE', 'THIRD_PARTY_NOTICES.md' ];

export interface ProjectInfo
{
    version : string;

    // The GitHub repository, which is also where installed copies look for updates.
    homepage : string;
}

//----------------------------------------------------------------------------------------------------------------------

// CMakeLists.txt's project() is the one place the version and repository are written down; padish compiles both in.
export function readProject() : ProjectInfo
{
    const listing = readFileSync(join(repoFolder, 'CMakeLists.txt'), 'utf8');
    const project = /project\(padish VERSION (\S+) HOMEPAGE_URL "([^"]+)"/.exec(listing);
    if(!project?.[1] || !project[2])
    {
        throw new Error('CMakeLists.txt has no project(padish VERSION ... HOMEPAGE_URL "...")');
    }
    return { version: project[1], homepage: project[2] };
}

export function resetFolder(folder : string) : void
{
    rmSync(folder, { recursive: true, force: true });
    mkdirSync(folder, { recursive: true });
}

//----------------------------------------------------------------------------------------------------------------------
