#!/usr/bin/env python3
"""Install the pinned CMOC and OS-9 libraries locally, without system changes."""
import argparse
from pathlib import Path
import subprocess

ROOT=Path(__file__).resolve().parents[1]
COMMIT='03f04a78f6426e84e2af72e26c8841adf18c4a8e'
REPOSITORY='https://github.com/stahta01/cmoc.git'

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--prefix',type=Path,default=ROOT/'.toolchain')
    parser.add_argument('--repository',default=REPOSITORY,help='Git repository or local mirror')
    args=parser.parse_args();prefix=args.prefix.expanduser().resolve();source=prefix/'src/cmoc'
    source.parent.mkdir(parents=True,exist_ok=True)
    if not source.exists():subprocess.run(['git','clone','--no-checkout',args.repository,str(source)],check=True)
    exists=subprocess.run(['git','-C',str(source),'cat-file','-e',COMMIT+'^{commit}'],capture_output=True)
    if exists.returncode:subprocess.run(['git','-C',str(source),'fetch','--depth','1','origin',COMMIT],check=True)
    subprocess.run(['git','-C',str(source),'checkout','--detach',COMMIT],check=True)
    for name in ['configure','install-sh','missing','depcomp','ylwrap']:
        path=source/name;path.chmod(path.stat().st_mode|0o111)
    logs=prefix/'logs';logs.mkdir(exist_ok=True)
    for stage,command in [('configure',['sh','configure','--disable-dependency-tracking',f'--prefix={prefix}']),
                          ('build',['make','-j4']),('install',['make','install'])]:
        log=logs/(stage+'.log');print(f'CMOC {stage}: {log}',flush=True)
        with log.open('w') as output:
            result=subprocess.run(command,cwd=source,stdout=output,stderr=subprocess.STDOUT)
        if result.returncode:raise RuntimeError(f'CMOC {stage} failed; see {log}')
    subprocess.run([str(prefix/'bin/cmoc'),'--version'],check=True)

if __name__=='__main__':
    try:main()
    except (OSError,RuntimeError,subprocess.CalledProcessError) as error:raise SystemExit('bootstrap-cmoc: '+str(error))
