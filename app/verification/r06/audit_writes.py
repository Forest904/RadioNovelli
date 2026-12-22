#!/usr/bin/env python3
"""Summarize traced writes by a real offline service, excluding test-fixture processes."""
import argparse
import json
from pathlib import Path
import re

EXEC = re.compile(r'^execve\("([^"]+)".*\) = 0')
SPAWN = re.compile(r'^(?:clone|clone3|fork|vfork)\(.*\) = ([0-9]+)$')
WRITE = re.compile(r'^(?:write|pwrite64|writev|pwritev|pwritev2)\(\d+<([^>]+)>.*\) = ([0-9]+)$')
MUTATION = re.compile(r'^(?:open|openat|openat2|creat|rename|renameat|renameat2|unlink|unlinkat|truncate|ftruncate)\(')
WRITE_FLAGS=("O_WRONLY","O_RDWR","O_CREAT","O_TRUNC","O_APPEND")

def audit(prefix, service, marker):
    def same_service(name):
        return Path(name).name==service or name=="/proc/self/exe"
    traces=sorted(prefix.parent.glob(prefix.name + ".*"))
    content={}
    executions={}
    children={}
    for path in traces:
        pid=int(path.suffix[1:])
        lines=path.read_text(errors="replace").splitlines()
        content[pid]=lines
        executions[pid]=[match.group(1) for line in lines if (match:=EXEC.match(line))]
        children[pid]=[int(match.group(1)) for line in lines if (match:=SPAWN.match(line))]
    leaders={pid for pid,names in executions.items()
             if any(Path(name).name==service for name in names)}
    selected=set(leaders)
    pending=list(leaders)
    while pending:
        for child in children.get(pending.pop(),[]):
            if child not in content or child in selected:
                continue
            # The service's worker threads retain the same executable. A
            # hardware/helper exec is a separate fixture actor, not the writer.
            if executions[child] and not any(same_service(name)
                                             for name in executions[child]):
                continue
            selected.add(child)
            pending.append(child)
    paths={}
    other_writes={}
    mutations=[]
    other_mutations=[]
    for pid in sorted(selected):
        lines=content[pid]
        for line in lines:
            match=WRITE.match(line)
            if match:
                path,count=match.group(1),int(match.group(2))
                if marker in path:
                    relative=path.split(marker,1)[1]
                    paths[relative]=paths.get(relative,0)+count
                elif path.startswith("/tmp/") or path.startswith("/persist/"):
                    other_writes[path]=other_writes.get(path,0)+count
            if MUTATION.match(line) and (
                not line.startswith(("open(","openat(","openat2(")) or
                any(flag in line for flag in WRITE_FLAGS)):
                if marker in line:
                    mutations.append(line.split(marker,1)[1].split('"',1)[0])
                else:
                    other_mutations += [path for path in re.findall(r'"(/(?:tmp|persist)/[^\"]+)"',line)
                                        if not path.endswith("/socket")]
    return {"schema":"radio4g-r06-service-writes-v1",
            "service":service,"service_processes":len(leaders),
            "service_threads":len(selected)-len(leaders),
            "bytes":sum(paths.values()),"files":paths,
            "other_tmp_or_persist_writes":other_writes,
            "mutation_count":len(mutations),
            "mutation_paths":sorted(set(mutations)),
            "other_tmp_or_persist_mutations":sorted(set(other_mutations))}

def within_budget(result, limit):
    """The fixture must complete its expected writes, all inside its root."""
    allowed=limit.get("allowed_other_mutation_patterns",[])
    allowed_writes=limit.get("allowed_other_write_patterns",[])
    other_bytes=sum(result["other_tmp_or_persist_writes"].values())
    return (result["service_processes"] >= limit["min_processes"] and
            (result["bytes"] == limit["expected_bytes"] if "expected_bytes" in limit else
             limit["min_bytes"] <= result["bytes"] <= limit["max_bytes"]) and
            (other_bytes == limit["expected_other_bytes"] if "expected_other_bytes" in limit
             else not result["other_tmp_or_persist_writes"]) and
            all(any(re.fullmatch(pattern,path) for pattern in allowed_writes)
                for path in result["other_tmp_or_persist_writes"]) and
            all(any(re.fullmatch(pattern,path) for pattern in allowed)
                for path in result["other_tmp_or_persist_mutations"]) and
            (not limit.get("require_mutations",True) or bool(result["mutation_paths"])) and
            (not limit.get("require_threads") or result["service_threads"] > 0))

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("trace_prefix",type=Path)
    parser.add_argument("--service",required=True)
    parser.add_argument("--marker",required=True,
                        help="unique fixture path component, e.g. /gallery/")
    parser.add_argument("--summary",action="store_true",help="omit individual fixture paths")
    args=parser.parse_args()
    result=audit(args.trace_prefix,args.service,args.marker)
    if args.summary:
        result["file_count"]=len(result.pop("files"))
        result["mutation_path_count"]=len(result.pop("mutation_paths"))
    print(json.dumps(result,indent=2))
    return 0 if result["service_processes"] else 1

if __name__=="__main__":
    raise SystemExit(main())
