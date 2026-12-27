#!/usr/bin/env python3
"""Packs the small Windows download: Play Voracity, the game's program, and the list of the files that Play Voracity fetches from GitHub.
make_download.py BUILD_FOLDER OUT.zip. BUILD_FOLDER holds a Windows build of the commit that is checked out. Its assets must be on GitHub's main, where nothing removes them."""
import subprocess
import sys
import zipfile
from pathlib import Path
REPO='TheFakeOri/voracity'
ROOT=Path(__file__).resolve().parent.parent
READ_ME='''Unpack this zip first (right-click, "Extract All"), then start "Play Voracity".

The first time it downloads the game's files, about {size} MB. You can close it at any time:
it goes on where it stopped. After that it starts the game at once.

If Windows says that it protected your PC, choose "More info" and "Run anyway".

For a newer version, unpack the new zip anywhere near this folder, for example beside it.
Files that did not change are taken from here, and only the others are downloaded.
'''
def git(*args): return subprocess.run(['git','-C',str(ROOT),*args],check=True,capture_output=True,text=True).stdout
def main():
    if len(sys.argv)!=3: sys.exit(__doc__)
    build,out=Path(sys.argv[1]),Path(sys.argv[2])
    if git('status','--porcelain','--untracked-files=no').strip(): sys.exit('There are changes that are not committed.')
    commit=git('log','-1','--format=%H','HEAD','--','assets').strip()          # the last one that changed them
    if git('rev-parse',f'{commit}:assets')!=git('rev-parse','HEAD:assets'): sys.exit(f'The assets of {commit[:7]} are not those of HEAD.')
    git('fetch','-q','origin','main')
    if subprocess.run(['git','-C',str(ROOT),'merge-base','--is-ancestor',commit,'FETCH_HEAD']).returncode: sys.exit(f'{commit[:7]}, the last change to the assets, is not in main on GitHub yet.')
    files=[]
    for line in git('-c','core.quotePath=false','ls-tree','-r','-l','HEAD','assets').splitlines():
        info,path=line.split('\t'); _,_,sha,size=info.split()
        files.append((sha,int(size),path))
    lines=[f'source https://raw.githubusercontent.com/{REPO}/{commit}/']+[f'{sha} {size} {path}' for sha,size,path in files]
    def program(folder,name):          # Visual Studio puts programs into a folder named after the configuration
        found=[p for p in (build/folder/name,build/folder/'Release'/name) if p.is_file()]
        if not found: sys.exit(f'{name} is not in {build/folder}.')
        return found[0]
    with zipfile.ZipFile(out,'w',zipfile.ZIP_DEFLATED,compresslevel=9) as z:
        z.write(program('src/launcher','Play Voracity.exe'),'Voracity/Play Voracity.exe')
        z.writestr('Voracity/Read me.txt',READ_ME.format(size=round(sum(f[1] for f in files)/1e7)*10).replace('\n','\r\n'))
        z.write(program('src/app','voracity.exe'),'Voracity/game/voracity.exe')
        z.write(program('src/app','steam_api64.dll'),'Voracity/game/steam_api64.dll')
        z.writestr('Voracity/game/speed-test.bat','voracity.exe --speed-test speed.txt\r\nnotepad speed.txt\r\n')
        z.writestr('Voracity/game/files.txt','\n'.join(lines)+'\n')
    print(f'{out}: {out.stat().st_size/1e6:.1f} MB, {len(files)} files to fetch, assets of {commit[:7]}')
main()
