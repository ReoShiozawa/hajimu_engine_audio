"""Native notifications test: never initialize an audio engine or play through a device."""
import json, os, subprocess, tempfile
from pathlib import Path
root=Path(__file__).resolve().parents[1]
plug=Path(os.environ["AUDIO_PLUGIN"]).resolve()
src='取り込む '+json.dumps(str(root/"ui_notices.jp"))+' として U\n取り込む '+json.dumps(str(plug))+' として P\n'+'''
function require(ok):
    if not ok then
        throw "notice contract failed"
    end
end
var cfg=U["notice_defaults"]()
var a=U["prepare_notice"](null,cfg,null,0,"warning","部品を選んでください")
require(a["ok"] and a["reason"]=="off" and a["live"]=="assertive" and a["text"]=="部品を選んでください" and len(a["pcm"])==0)
cfg["enable"]=true
var missing=U["prepare_notice"](null,cfg,null,0,"info","完了")
require(missing["reason"]=="unavailable" and missing["text"]=="完了")
var kinds=["info","complete","warning"]
var i=0
for kind in kinds:
    var a=U["prepare_notice"](P,cfg,0,750,kind,"表示用テキスト")
    require(a["emitted"] and a["lastCueMS"]==750 and a["sampleRate"]==48000)
    var samples=a["pcm"]
    require(len(samples)==384+288*i and samples[0]==0 and samples[len(samples)-1]==0)
    var energy=0
    var k=0
    while k<len(samples):
        require(abs(samples[k])<=.100001 and samples[k]==-samples[k+1])
        energy+=samples[k]*samples[k]
        k+=2
    end
    require(energy>0)
    var below=U["prepare_notice"](P,cfg,750,1499,kind,"まだ読める")
    require(below["reason"]=="rate-limited" and len(below["pcm"])==0 and below["text"]=="まだ読める")
    i+=1
end
var rewind=U["prepare_notice"](P,cfg,2000,100,"warning","時刻")
require(rewind["reason"]=="invalid-policy" and rewind["text"]=="時刻")
cfg["gain"]=.26
require(U["prepare_notice"](P,cfg,null,10,"info","通知")["reason"]=="invalid-policy")
require(P["通知PCM"](true,1.5,.1)==null and P["通知PCM"](true,99,.1)==null and P["通知PCM"](true,0,.26)==null)
require(len(P["通知PCM"](false,0,.1))==0 and len(P["通知PCM"](true,1,0))==0)
print("PASS: visual fallback, missing plugin, silent default, threshold, monotone time, bounded independent PCM, all 3 event categories")
'''
with tempfile.TemporaryDirectory() as d:
    p=Path(d)/"check.jp";p.write_text(src)
    subprocess.run([os.environ["HAJIMU"],str(p)],check=True,timeout=15)
