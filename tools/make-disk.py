#!/usr/bin/env python3
"""Package cmds/ and the sample document in a fresh OS-9 disk image."""
import argparse
import os
from pathlib import Path
import re
import subprocess
import tempfile

ROOT=Path(__file__).resolve().parents[1]

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--os9',default='os9',help='Toolshed OS-9 utility')
    parser.add_argument('image',type=Path)
    args=parser.parse_args()
    def os9(*values):
        result=subprocess.run([args.os9,*map(str,values)],capture_output=True,text=True)
        failed=re.search(r'(?im)^(?:[\w-]+:\s+error\s+\d+\b|error:\s*\d+\b)',result.stdout+result.stderr)
        if result.returncode or failed:raise RuntimeError(result.stdout+result.stderr)
        return result.stdout
    image=args.image.expanduser().absolute()
    # Rebuilding replaces this generated artifact. Never replace an open disk.
    try:
        handles=subprocess.run(['lsof','-t','--',str(image)],capture_output=True,text=True)
        if handles.returncode==0 and handles.stdout.strip():raise RuntimeError('Close the disk image before rebuilding it')
    except FileNotFoundError:
        pass
    image.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='.ws-disk-',dir=image.parent) as temporary:
        staged=Path(temporary)/'ws.dsk';back=Path(temporary)/'readback'
        os9('format','-e','-l8192','-nWordStar',staged)
        os9('makdir',f'{staged},CMDS');os9('makdir',f'{staged},DOCS')
        files=sorted((ROOT/'cmds').iterdir())
        for source in files+[ROOT/'docs/ALICE.TXT']:
            directory='DOCS' if source.name=='ALICE.TXT' else 'CMDS'
            target=f'{staged},{directory}/{source.name}'
            os9('copy',source,target)
            if directory=='CMDS':os9('attr','-r','-pr','-e','-pe',target)
            else:os9('attr','-r','-w','-pr','-pw',target)
            os9('copy','-r',target,back)
            if back.read_bytes()!=source.read_bytes():raise RuntimeError('Readback mismatch: '+source.name)
        os.replace(staged,image)
    print(f'Created {image}: 2 MiB, {len(files)} runtime files in /CMDS, /DOCS/ALICE.TXT; all files verified')

if __name__=='__main__':
    try:main()
    except (OSError,RuntimeError) as error:raise SystemExit('make-disk: '+str(error))
