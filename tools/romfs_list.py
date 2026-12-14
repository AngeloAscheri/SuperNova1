"""Write runtime/romfs_files.h: both games' romfs files and their sizes (names and sizes only), from extracted/<game>.

Run from the repo root: tools/venv/Scripts/python.exe tools/romfs_list.py
"""
import os

GAMES = (('smg1', 'Super Mario Galaxy'), ('smg2', 'Super Mario Galaxy 2'))
with open('runtime/romfs_files.h', 'w', newline='\n', encoding='utf8') as f:
    f.write("// Super Mario Galaxy's and Super Mario Galaxy 2's v1.2.0 game data: their romfs files and sizes (names and sizes\n"
            "// only; made by tools/romfs_list.py). runtime/romfs_build.c romfs_check_files checks a romfs folder against it.\n"
            '#pragma once\n\ntypedef struct { const char *path; unsigned long long size; } RomfsFile;\n')
    for game, name in GAMES:
        root = f'extracted/{game}/romfs'
        files = []
        for d, _, names in os.walk(root):
            for n in names:
                p = os.path.join(d, n)
                files.append((os.path.relpath(p, root).replace(os.sep, '/'), os.path.getsize(p)))
        files.sort()
        f.write(f'\n// {name}\nstatic const RomfsFile k_romfs_{game}[] = {{\n')
        f.writelines(f'    {{"{p}", {s}ull}},\n' for p, s in files)
        f.write('};\n')
        print(game, len(files), 'files')
