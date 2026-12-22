"""Report semantic DT deltas, resolving relocated phandles before comparison."""
import json
from pathlib import Path
import struct
import sys

def tree(path):
    data=Path(path).read_bytes()
    magic,total,off,strings=struct.unpack_from('>4I',data)
    assert magic==0xd00dfeed and total<=len(data)
    stack=[]; result={}; pos=off
    while True:
        token=struct.unpack_from('>I',data,pos)[0]; pos+=4
        if token==1:
            end=data.index(0,pos); name=data[pos:end].decode(); pos=(end+4)&~3
            stack.append(name); result['/'.join(stack) or '/']={}
        elif token==2: stack.pop()
        elif token==3:
            length,index=struct.unpack_from('>2I',data,pos); pos+=8
            name=data[strings+index:data.index(0,strings+index)].decode()
            result['/'.join(stack) or '/'][name]=data[pos:pos+length]; pos=(pos+length+3)&~3
        elif token==4: pass
        elif token==9: return result
        else: raise ValueError(token)

def compare(left,right):
    a,b=tree(left),tree(right)
    def handles(t):
        return {int.from_bytes(v['phandle'],'big'):k for k,v in t.items() if 'phandle' in v}
    ah,bh=handles(a),handles(b)
    changes=[]
    for node in sorted(a.keys()|b.keys()):
        if node not in a or node not in b:
            changes.append([node,'node added' if node in b else 'node removed']); continue
        for prop in sorted(a[node].keys()|b[node].keys()):
            x,y=a[node].get(prop),b[node].get(prop)
            if x==y or prop in ('phandle','linux,phandle'): continue
            if x is not None and y is not None and len(x)==len(y) and len(x)%4==0:
                pairs=zip(struct.unpack('>'+str(len(x)//4)+'I',x),struct.unpack('>'+str(len(y)//4)+'I',y))
                if all(u==v or (u in ah and v in bh and ah[u]==bh[v]) for u,v in pairs): continue
            changes.append([node,prop,x.hex() if x is not None else None,y.hex() if y is not None else None])
    return changes

if __name__=='__main__':
    changes=compare(sys.argv[1],sys.argv[2])
    print(json.dumps(changes,indent=2))
