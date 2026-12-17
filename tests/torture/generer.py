#!/usr/bin/env python3
# Données de torture d'Inkwell : projets de 30 000 fichiers avec historique Git, cahier de
# 10 000 notes, fichiers extrêmes. Tout est inventé, toujours pareil (graine fixe).
#
#   generer.py <dossier vide> [nombre de projets]
import json,os,random,shutil,subprocess,sys
R=os.path.abspath(sys.argv[1]); NB=int(sys.argv[2]) if len(sys.argv)>2 else 3; random.seed(7)
W=[f"{a}{b}" for a in "compte client facture serveur reseau paquet module config lecture ecriture index cache table ligne colonne valeur erreur journal session projet".split() for b in ["","Id","List","Map","_total","Handler","Max","Min"]]
w=lambda:random.choice(W)
def py(n):
    o=["import os","import sys",""]
    while len(o)<n:
        o+=[f"def {w()}_{random.randint(0,9999)}({w()}, {w()}2):",f'    """Traite {w()} et {w()}."""',f"    resultat = {w()}2 + {random.randint(0,999)}",f"    for i in range({random.randint(1,99)}):",f"        if i % 2 == 0:",f"            print(f'{w()} {{i}}', resultat)",f"    return resultat  # {w()}",""]
    return "\n".join(o)+"\n"
def cpp(n):
    o=["#include <vector>","#include <string>",""]
    while len(o)<n:
        o+=[f"int {w()}_{random.randint(0,9999)}(int {w()}, const std::string &{w()}s)","{",f"    // {w()} {w()}",f"    if ({w()} > {random.randint(0,99)}) {{",f"        return {random.randint(0,99)};","    }",f"    return compute({w()}, \"{w()}\");","}",""]
    return "\n".join(o)+"\n"
def sh(n):
    o=["#!/bin/bash","set -e"]
    while len(o)<n: o+=[f"{w()}=\"$(date +%s)\"",f"if [ -n \"${w()}\" ]; then",f"    echo \"{w()} {w()}\"","fi"]
    return "\n".join(o)+"\n"
def md(n):
    o=[f"# {w()}",""]
    while len(o)<n: o+=[f"## {w()} {w()}","",f"Texte **{w()}** et *{w()}* avec `{w()}` "*3,"",f"- {w()}",f"- {w()}","","```python",f"{w()} = {random.randint(0,99)}","```","","| a | b |","|---|---|",f"| {w()} | {w()} |",""]
    return "\n".join(o)+"\n"
def put(p,t):
    p=os.path.join(R,p); os.makedirs(os.path.dirname(p),exist_ok=True); open(p,"w").write(t)
k=[("py",py),("cpp",cpp),("sh",sh),("md",md)]
N=30000
for i in range(N):
    e,f=random.choice(k); put(f"projet1/mod{i//1000:02d}/sous{(i//50)%20:02d}/f{i:05d}.{e}",f(random.choice([20,40,80,150])))
for i in range(40):
    e,f=k[i%3]; put(f"projet1/travail/t{i:02d}.{e}",f(2000))
put("projet1/travail/LISEZMOI.md",md(4000))
put("projet1/gros/enorme.py",py(100000)); put("projet1/gros/dixmille.py",py(10000)); put("projet1/gros/vingtmille.cpp",cpp(20000))
put("projet1/gros/uneligne.json",json.dumps([{w():random.random(),"t":w()} for _ in range(120000)]))
with open(R+"/projet1/gros/journal.log","w") as f:
    for i in range(1000000): f.write(f"2026-12-17 08:{i//60%60:02d}:{i%60:02d} INFO {w()} {w()} requete {i} traitee en {i%997} ms sur serveur {i%31}\n")
open(R+"/projet1/.gitignore","w").write("gros/journal.log\n")
H=R+"/home"; os.makedirs(H+"/.config/inkwell",exist_ok=True); os.makedirs(H+"/run",mode=0o700,exist_ok=True)
open(H+"/.gitconfig","w").write("[user]\nname=Test\nemail=test@example.org\n[init]\ndefaultBranch=main\n[gc]\nauto=0\n[maintenance]\nauto=false\n")
open(H+"/.config/inkwell/config.json","w").write(json.dumps({"notebook":{"path":R+"/cahier"}}))
# historique
P=R+"/projet1"; env=dict(os.environ,HOME=H)
g=lambda *a,**q:subprocess.run(["git","-C",P,*a],check=True,env=env,stdout=subprocess.DEVNULL,**q)
g("init","-q"); g("add","-A"); g("commit","-qm","Base")
o=[]
for i in range(5000):
    b=f"refs/heads/b{i%25}" if i%3==0 else "refs/heads/histoire"
    t=f"v {i}\n"
    o.append(f"commit {b}\ncommitter Test <test@example.org> {1700000000+i*3600} +0000\ndata {len(f'Commit {i} '+W[i%160])}\nCommit {i} {W[i%160]}\n"+("from refs/heads/main^0\n" if i in(0,1) or (i%3==0 and i<75) else "")+f"M 100644 inline hist/h{i%200}.txt\ndata {len(t)}\n{t}\n")
g("fast-import","--quiet",input="".join(o).encode())
# cahier
for i in range(10000):
    t=["contact","projet","reunion"][i%3]
    put(f"cahier/{t}s/Note {i:05d}.md",f"---\ntype: {t}\nville: {w()}\nstatut: {random.choice(['ouvert','clos','attente'])}\nmontant: {random.randint(1,99999)}\n---\n# Note {i}\n\n"+"\n".join(f"Voir [[Note {random.randint(0,9999):05d}]] pour {w()} #{w()}" for _ in range(random.randint(2,25)))+"\n\n"+md(30))

for i in range(2,NB+1): shutil.copytree(P,R+f"/projet{i}",symlinks=True)
