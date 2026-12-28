#include "MobileStageVideo.h"
#include <emscripten.h>
#include <string>

EM_JS(int, dt_video_open, (const char* cpath), {
	var path = UTF8ToString(cpath);
	var V = Module.__dtv || (Module.__dtv = { vids: [] });
	if (!Module.__dtvOpenM2v) Module.__dtvOpenM2v = function (V, path, bytes, movieUrl, feed) {
		var url;
		try { url = Module.__m2vUrl || new URL("m2vdec.js", document.baseURI).href; } catch (e) { url = "m2vdec.js"; }
		var src = [
			"var M=null,D=null,gops=[],fps=29.97,idx=0,queue=0,want=0,eof=false,gen=0;",
			"var parts=[],size=0,P=0,off=0,ended=false,streaming=false,scanAt=0,pics=0,START=2097152;",
			"function scanMore(base,upto){var b=D.HEAPU8;for(var i=scanAt;i+3<upto;i++){var q=base+i;if(b[q+2]>1){i+=2;continue;}if(b[q]===0&&b[q+1]===0&&b[q+2]===1){var c=b[q+3];if(c===0xB3)gops.push({o:i,f:pics});else if(c===0x00)pics++;i+=3;}}scanAt=Math.max(scanAt,upto-3);}",
			"function seekTo(fr){var g=gops[0]||{o:0,f:0};for(var i=0;i<gops.length;i++)if(gops[i].f<=fr)g=gops[i];M._m2v_seek(g.o);idx=g.f;eof=false;while(idx<fr-1&&M._m2v_next(0)>0)idx++;}",
			"function pump(){while(M&&!eof&&queue<4&&idx/fps<=want+0.6){var late=idx/fps<want-0.05;var r=M._m2v_next(late?0:1);if(r<0)break;if(r===0){eof=true;break;}if(late){idx++;continue;}var w=M._m2v_width(),h=M._m2v_height();var px=new Uint8Array(M.HEAPU8.buffer,M._m2v_rgba(),w*h*4).slice();postMessage({type:'frame',gen:gen,t:idx/fps,w:w,h:h,buf:px.buffer},[px.buffer]);idx++;queue++;}}",
			"function fail(err){M=null;postMessage({type:'error',message:String(err)});}",
			"function begin(p,len,have,done){D._m2v_lowres(1);if(!D._m2v_open(p,len)){fail('decoder open failed');return;}D._m2v_avail(have,done?1:0);scanMore(p,have);M=D;M._m2v_next(0);fps=M._m2v_fps()||29.97;M._m2v_seek(0);idx=0;eof=false;postMessage({type:'ready',fps:fps,gops:gops.length});pump();}",
			"function sink(){if(!D||!streaming)return;if(size&&!P){P=D._malloc(size);if(!P){streaming=false;fail('out of memory for the movie');return;}}",
			"while(P&&parts.length){var c=parts.shift();var n=Math.min(c.length,size-off);if(n>0)D.HEAPU8.set(c.subarray(0,n),P+off);off+=n;}",
			"if(!P)return;if(!M){if(off>=START||ended)begin(P,size,off,ended);return;}M._m2v_avail(off,ended?1:0);scanMore(P,off);if(ended)streaming=false;pump();}",
			"function sinkUnsized(){var len=0;for(var i=0;i<parts.length;i++)len+=parts[i].length;var p=D._malloc(len);if(!p){fail('out of memory for the movie');return;}var o=0;while(parts.length){var c=parts.shift();D.HEAPU8.set(c,p+o);o+=c.length;}begin(p,len,len,true);}",
			"onmessage=function(e){var m=e.data;",
			"if(m.type==='init'){streaming=!!m.stream;importScripts(m.url);createM2v({locateFile:function(f){return new URL(f,m.url).href;}}).then(function(mod){D=mod;if(streaming){if(ended&&!size){streaming=false;sinkUnsized();}else sink();return null;}return m.movieUrl?fetch(m.movieUrl).then(function(r){if(!r.ok)throw new Error('movie fetch '+r.status);return r.arrayBuffer();}):m.buf;}).then(function(ab){if(!ab)return;var b=new Uint8Array(ab);var p=D._malloc(b.length);if(!p)throw new Error('out of memory for the movie');D.HEAPU8.set(b,p);var len=b.length;b=null;ab=null;begin(p,len,len,true);}).catch(fail);return;}",
			"if(m.type==='size'){size=m.n;sink();return;}",
			"if(m.type==='chunk'){parts.push(new Uint8Array(m.buf));sink();return;}",
			"if(m.type==='end'){ended=true;if(D&&streaming){if(!size){streaming=false;sinkUnsized();}else sink();}return;}",
			"if(m.type==='fail'){streaming=false;parts=[];if(!M)fail('movie read failed: '+m.message);else{ended=true;M._m2v_avail(off,1);}return;}",
			"if(!M){if(m.type==='want'){want=m.t;gen=m.gen;}return;}",
			"if(m.type==='want'){want=m.t;var fr=Math.max(0,Math.floor(m.t*fps));if(fr<idx-queue-2||fr>idx+fps*3){gen=m.gen;queue=0;seekTo(fr);}pump();}",
			"else if(m.type==='ack'){queue=Math.max(0,queue-m.n);pump();}};"
		].join("\n");
		var w = new Worker(URL.createObjectURL(new Blob([src], { type: "text/javascript" })));
		var vid = { m2v: true, worker: w, out: [], show: null, dirty: false, tex: null, texId: 0, gen: 0, lastT: -1, fps: 29.97, ready: false, failed: false };
		w.onmessage = function (e) {
			var m = e.data;
			if (m.type === "frame") { if (m.gen === vid.gen) vid.out.push(m); else w.postMessage({ type: "ack", n: 1 }); }
			else if (m.type === "ready") { vid.ready = true; vid.fps = m.fps; console.log("[video] " + path + ": MPEG-2 decoder ready, " + m.fps.toFixed(3) + " fps, " + m.gops + " GOPs"); }
			else if (m.type === "error") { vid.failed = true; console.warn("[video] MPEG-2: " + m.message); }
		};
		w.onerror = function (e) { vid.failed = true; console.warn("[video] MPEG-2 worker: " + (e.message || "failed")); };
		if (feed) {
			w.postMessage({ type: "init", url: url, stream: true });
			feed(function (n) { w.postMessage({ type: "size", n: n }); },
				function (chunk) { w.postMessage({ type: "chunk", buf: chunk }, [chunk]); },
				function () { w.postMessage({ type: "end" }); },
				function (msg) { w.postMessage({ type: "fail", message: String(msg) }); });
		}
		else if (movieUrl) w.postMessage({ type: "init", url: url, movieUrl: movieUrl });
		else { var buf = bytes.buffer.slice(bytes.byteOffset, bytes.byteOffset + bytes.byteLength); w.postMessage({ type: "init", url: url, buf: buf }, [buf]); }
		V.vids.push(vid);
		return V.vids.length;
	};
	var feed = Module.__movieFeed && /\.m2v$/i.test(path) ? Module.__movieFeed(path) : null;
	if (feed) return Module.__dtvOpenM2v(V, path, null, null, feed);
	var movieUrl = Module.__movieUrl && /\.m2v$/i.test(path) ? Module.__movieUrl(path) : null;
	if (movieUrl) return Module.__dtvOpenM2v(V, path, null, movieUrl);
	var bytes;
	try { bytes = FS.readFile(path); } catch (e) { console.warn("[video] can't read " + path); return 0; }
	var sig = String.fromCharCode(bytes[0], bytes[1], bytes[2], bytes[3]);
	if (bytes[0] === 0 && bytes[1] === 0 && bytes[2] === 1 && bytes[3] === 0xB3) return Module.__dtvOpenM2v(V, path, bytes);
	if (sig !== "CRID") { console.warn("[video] format not supported yet: " + path); return 0; }
	if (typeof VideoDecoder === "undefined") { console.warn("[video] this browser has no WebCodecs video decoder"); return 0; }
	var dv = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
	var parts = [], total = 0, o = 0;
	while (o + 16 <= bytes.length) {
		var s = String.fromCharCode(bytes[o], bytes[o + 1], bytes[o + 2], bytes[o + 3]);
		var size = dv.getUint32(o + 4);
		if (size < 8 || o + 8 + size > bytes.length) break;
		if (s === "@SFV") {
			var po = bytes[o + 9], pad = dv.getUint16(o + 10), type = bytes[o + 15] & 3;
			if (type === 0) {
				var st = o + 8 + po, n = size - po - pad;
				if (n > 0) { parts.push(bytes.subarray(st, st + n)); total += n; }
			}
		}
		o += 8 + size;
	}
	var ivf = new Uint8Array(total), q = 0;
	for (var i = 0; i < parts.length; i++) { ivf.set(parts[i], q); q += parts[i].length; }
	if (total < 32 || String.fromCharCode(ivf[0], ivf[1], ivf[2], ivf[3]) !== "DKIF") { console.warn("[video] USM has no IVF video stream: " + path); return 0; }
	var iv = new DataView(ivf.buffer);
	var hl = iv.getUint16(6, true) || 32;
	var fourcc = String.fromCharCode(ivf[8], ivf[9], ivf[10], ivf[11]);
	var w = iv.getUint16(12, true), h = iv.getUint16(14, true);
	var rate = iv.getUint32(16, true) || 30, scale = iv.getUint32(20, true) || 1;
	var codec = fourcc === "VP90" ? "vp09.00.10.08" : fourcc === "VP80" ? "vp8" : fourcc === "AV01" ? "av01.0.05M.08" : "";
	if (!codec) { console.warn("[video] unknown codec " + fourcc + " in " + path); return 0; }
	var frames = [], p = hl;
	while (p + 12 <= ivf.length) {
		var fsz = iv.getUint32(p, true);
		var pts = iv.getUint32(p + 4, true) + iv.getUint32(p + 8, true) * 4294967296;
		if (p + 12 + fsz > ivf.length) break;
		var d = ivf.subarray(p + 12, p + 12 + fsz), b0 = d[0];
		var key = codec === "vp8" ? (b0 & 1) === 0 : ((b0 >> 3) & 1) === 0 && ((b0 >> 2) & 1) === 0;
		frames.push({ t: pts * scale / rate, key: key, d: d });
		p += 12 + fsz;
	}
	if (!frames.length) { console.warn("[video] no frames in " + path); return 0; }
	var vid = { frames: frames, w: w, h: h, codec: codec, next: 0, out: [], show: null, dirty: false, dec: null, lastT: -1, tex: null, texId: 0, gen: 0 };
	vid.restart = function (t) {
		if (vid.dec) { try { vid.dec.close(); } catch (e) {} }
		vid.out.forEach(function (f) { f.close(); }); vid.out = [];
		var gen = ++vid.gen;
		vid.dec = new VideoDecoder({
			output: function (f) { if (gen !== vid.gen) { f.close(); return; } vid.out.push(f); },
			error: function (e) { console.warn("[video] decode error: " + e.message); }
		});
		vid.dec.configure({ codec: vid.codec, codedWidth: vid.w, codedHeight: vid.h, optimizeForLatency: true });
		var k = 0;
		for (var i = 0; i < vid.frames.length && vid.frames[i].t <= t; i++) if (vid.frames[i].key) k = i;
		while (k > 0 && !vid.frames[k].key) k--;
		vid.next = k;
	};
	V.vids.push(vid);
	console.log("[video] " + path + ": " + fourcc + " " + w + "x" + h + ", " + frames.length + " frames");
	return V.vids.length;
});

EM_JS(int, dt_video_frame, (int handle, double t), {
	var V = Module.__dtv; var vid = V && V.vids[handle - 1];
	if (!vid) return 0;
	if (vid.m2v) {
		try {
			if (vid.failed) return vid.texId;
			if (Math.abs(t - vid.lastT) > 0.0005) {
				if (t < vid.lastT - 0.3 || t > vid.lastT + 3.0) { vid.gen++; var drop = vid.out.length; vid.out = []; if (drop) vid.worker.postMessage({ type: "ack", n: drop }); }
				vid.lastT = t;
				vid.worker.postMessage({ type: "want", t: t, gen: vid.gen });
			}
			var used = 0, pick = null;
			while (vid.out.length && vid.out[0].t <= t + 0.001) { pick = vid.out.shift(); used++; }
			if (used) vid.worker.postMessage({ type: "ack", n: used });
			if (pick) {
				var gl = GLctx;
				if (!vid.tex) { vid.tex = gl.createTexture(); vid.texId = GL.getNewId(GL.textures); vid.tex.name = vid.texId; GL.textures[vid.texId] = vid.tex; }
				var prev = gl.getParameter(gl.TEXTURE_BINDING_2D);
				gl.bindTexture(gl.TEXTURE_2D, vid.tex);
				gl.pixelStorei(gl.UNPACK_ALIGNMENT, 4);
				if (vid.texW === pick.w && vid.texH === pick.h) gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, pick.w, pick.h, gl.RGBA, gl.UNSIGNED_BYTE, new Uint8Array(pick.buf));
				else { gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA, pick.w, pick.h, 0, gl.RGBA, gl.UNSIGNED_BYTE, new Uint8Array(pick.buf)); vid.texW = pick.w; vid.texH = pick.h; }
				gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.LINEAR);
				gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.LINEAR);
				gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
				gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
				gl.bindTexture(gl.TEXTURE_2D, prev);
			}
		} catch (e) { console.warn("[video] " + e.message); }
		return vid.texId;
	}
	try {
		if (!vid.dec || vid.dec.state === "closed" || t < vid.lastT - 0.3 || (vid.next < vid.frames.length && t > vid.frames[vid.next].t + 3.0)) vid.restart(t);
		vid.lastT = t;
		while (vid.next < vid.frames.length && vid.dec.decodeQueueSize < 4 && vid.out.length < 8 && vid.frames[vid.next].t <= t + 1.0) {
			var fr = vid.frames[vid.next++];
			vid.dec.decode(new EncodedVideoChunk({ type: fr.key ? "key" : "delta", timestamp: Math.round(fr.t * 1e6), data: fr.d }));
		}
		while (vid.out.length && vid.out[0].timestamp / 1e6 <= t + 0.001) {
			if (vid.show) vid.show.close();
			vid.show = vid.out.shift(); vid.dirty = true;
		}
		if (vid.dirty && vid.show) {
			var gl = GLctx;
			if (!vid.tex) {
				vid.tex = gl.createTexture();
				vid.texId = GL.getNewId(GL.textures);
				vid.tex.name = vid.texId;
				GL.textures[vid.texId] = vid.tex;
			}
			var prev = gl.getParameter(gl.TEXTURE_BINDING_2D);
			gl.bindTexture(gl.TEXTURE_2D, vid.tex);
			gl.pixelStorei(gl.UNPACK_FLIP_Y_WEBGL, false);
			gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA, gl.RGBA, gl.UNSIGNED_BYTE, vid.show);
			gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.LINEAR);
			gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.LINEAR);
			gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
			gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
			gl.bindTexture(gl.TEXTURE_2D, prev);
			vid.dirty = false;
		}
	} catch (e) { console.warn("[video] " + e.message); }
	return vid.texId;
});

EM_JS(void, dt_video_close, (int handle), {
	var V = Module.__dtv; var vid = V && V.vids[handle - 1];
	if (!vid) return;
	if (vid.m2v) { try { vid.worker.terminate(); } catch (e) {} if (vid.tex) { GLctx.deleteTexture(vid.tex); GL.textures[vid.texId] = null; } V.vids[handle - 1] = null; return; }
	try { if (vid.dec) vid.dec.close(); } catch (e) {}
	vid.out.forEach(function (f) { f.close(); }); vid.out = [];
	if (vid.show) { vid.show.close(); vid.show = null; }
	if (vid.tex) { GLctx.deleteTexture(vid.tex); GL.textures[vid.texId] = null; vid.tex = null; }
	V.vids[handle - 1] = null;
});

namespace Comfy::Diva3D
{
	namespace
	{
		class WebStageVideo final : public MobileStageVideo
		{
		public:
			~WebStageVideo() override { if (handle) dt_video_close(handle); }
			bool Open(const std::string& path) override
			{
				if (handle) { dt_video_close(handle); handle = 0; }
				handle = dt_video_open(path.c_str());
				return handle != 0;
			}
			unsigned Frame(double seconds) override { return handle ? static_cast<unsigned>(dt_video_frame(handle, seconds)) : 0u; }
		private:
			int handle = 0;
		};
	}

	std::unique_ptr<MobileStageVideo> CreateMobileStageVideo()
	{
		return std::make_unique<WebStageVideo>();
	}
}
