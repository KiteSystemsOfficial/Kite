"""Precompute the first 24 attention layers of public, constant instructions."""
import subprocess,re,json
from pathlib import Path
root=Path(__file__).resolve().parent.parent
build=root/'build'
def make_fixed(model):
    prompts=[]
    for source,tag in [('personalise.inc','You are Gemma, a local assistant'),
                       ('assistant.inc','You are Gemma in Firefox.'),
                       ('assistant.inc','Use only the supplied WhatsApp conversation.'),
                       ('language.inc','Answer the question briefly using only the quoted file.')]:
        text=(root/'kernel'/source).read_text()
        match=re.findall('"'+re.escape(tag)+'[^"\\n]*"',text)
        if len(match)!=1:raise RuntimeError('Update the public instruction list for '+source)
        prompts.append(json.loads(match[0]))
    header='static const char *fixed[]={'+','.join(map(json.dumps,prompts))+'};'
    (build/'instructions.h').write_text(header)
    subprocess.run(['clang','-O3','-ffp-contract=off','-fno-strict-aliasing','-I'+str(root),
        '-I'+str(build),root/'src/fixed.c','-o',build/'fixed','-lm'],check=True)
    block=build/'fixed.bin'
    with block.open('wb') as out:
        subprocess.run([build/'fixed',model],stdout=out,check=True)
    if not 16<block.stat().st_size<=64<<20:raise RuntimeError('Public instructions exceed space')
    return block
