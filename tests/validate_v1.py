import argparse, csv, io, json, subprocess, statistics
from pathlib import Path

def validate(raw):
    op,lot,summary=[list(csv.DictReader(io.StringIO(x))) for x in raw.strip().split('\n\n')]
    result={}
    for pol in ('FIFO','SNO'):
        ops=[{k:int(v) for k,v in x.items() if k!='policy'} for x in op if x['policy']==pol]
        lots=[{k:int(v) for k,v in x.items() if k!='policy'} for x in lot if x['policy']==pol]
        assert len(ops)==36 and len(lots)==12 and len({(x['lot'],x['stage']) for x in ops})==36
        paused=0
        for x in ops:
            assert x['required']==7+(x['lot']*5+x['stage']*4)%8
            downtime=max(0,min(x['end'],50)-max(x['start'],30)) if (x['stage'],x['tool'])==(1,0) else 0
            assert x['end']-x['start']-downtime==x['required']
            assert not ((x['stage'],x['tool'])==(1,0) and 30<=x['start']<50)
            paused+=downtime
        for l in lots:
            xs=sorted((x for x in ops if x['lot']==l['lot']),key=lambda x:x['stage'])
            assert [x['stage'] for x in xs]==[0,1,2] and xs[0]['start']>=l['arrival']
            assert xs[0]['end']<=xs[1]['start'] and xs[1]['end']<=xs[2]['start']
            assert xs[2]['end']==l['completion'] and l['flow']==l['completion']-l['arrival']
        for s in range(3):
            for t in range(2):
                xs=sorted((x for x in ops if (x['stage'],x['tool'])==(s,t)),key=lambda x:x['start'])
                assert all(a['end']<=b['start'] for a,b in zip(xs,xs[1:]))
        mk=max(x['completion'] for x in lots);mf=statistics.mean(x['flow'] for x in lots)
        row=next(x for x in summary if x['policy']==pol)
        assert int(row['completed'])==12 and int(row['makespan'])==mk and abs(float(row['mean_flow'])-mf)<.011 and int(row['paused_ticks'])==paused
        result[pol]={'completed':12,'makespan_ticks':mk,'mean_flow_ticks':round(mf,2),'throughput_lots_per_tick':round(12/mk,4),'paused_ticks':paused,'operations_checked':36}
    return result
if __name__=='__main__':
    parser=argparse.ArgumentParser(description='Validate baseline fixed scenario')
    parser.add_argument('--exe',type=Path,required=True)
    parser.add_argument('--output',type=Path)
    parser.add_argument('--baseline',type=Path)
    args=parser.parse_args()
    if not __debug__:
        raise RuntimeError('Run validation without Python -O')
    exe=str(args.exe.resolve(strict=True))
    a=subprocess.check_output([exe],text=True,timeout=10)
    b=subprocess.check_output([exe],text=True,timeout=10)
    assert a==b
    r=validate(a)
    if args.baseline:
        assert r==json.loads(args.baseline.read_text(encoding='utf-8'))
    if args.output:
        args.output.write_text(json.dumps(r,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(r,indent=2))
    print('PASS deterministic, 72 ops, stage precedence, occupancy, exact paused processing, summary metrics')
