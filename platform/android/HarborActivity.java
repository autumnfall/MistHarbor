package studio.mistharbor.game;

import android.app.Activity;
import android.content.Intent;
import android.net.Uri;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.Rect;
import android.media.AudioAttributes;
import android.media.AudioFormat;
import android.media.AudioTrack;
import android.os.Build;
import android.os.Bundle;
import android.os.SystemClock;
import android.util.AtomicFile;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;
import android.view.WindowInsets;
import android.widget.Toast;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.util.Arrays;

public final class HarborActivity extends Activity {
    static { System.loadLibrary("mistharbor"); }
    private static native void boot(int seed);
    private static native int resize(int height);
    private static native boolean frame(Bitmap bitmap, int millis);
    private static native void touch(int type, int x, int y);
    private static native boolean key(int code);
    private static native boolean restore(byte[] bytes);
    private static native byte[] snapshot();
    private static native int transfer();
    private static native byte[] copySlot(boolean pending);
    private static native byte[] table();
    private static native void complete(int result, byte[] bytes);
    // Matches Transfer and TransferResult in app.hpp.
    private static final int EXPORT=1,IMPORT=2,UNDO=3,APPLY=4,CSV=5;
    private static final int FAIL=0,OK=1,CANCEL=2,MISSING=3,INVALID=4;
    private static final int SLOT=2048;
    private boolean picking;
    private static native void saved(boolean success);

    private static native int sound();
    private static native void noSound();
    private static native int sampleRate();
    private static native short[] sample(int id);
    private final AudioTrack[] tracks=new AudioTrack[7];
    private int lastCue;
    private boolean musicPlaying;

    // MODE_STATIC leaves playback and the loop clock to Android. The muted
    // path allocates no tracks, and lifecycle hooks pause all output.
    private AudioTrack track(int n) {
        if (tracks[n]!=null) return tracks[n];
        short[] pcm=sample(n);
        AudioTrack t=new AudioTrack.Builder()
            .setAudioAttributes(new AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_GAME)
                .setContentType(n==0?AudioAttributes.CONTENT_TYPE_MUSIC:AudioAttributes.CONTENT_TYPE_SONIFICATION).build())
            .setAudioFormat(new AudioFormat.Builder().setSampleRate(sampleRate())
                .setChannelMask(AudioFormat.CHANNEL_OUT_MONO).setEncoding(AudioFormat.ENCODING_PCM_16BIT).build())
            .setBufferSizeInBytes(pcm.length*2).setTransferMode(AudioTrack.MODE_STATIC).build();
        tracks[n]=t;
        if (t.write(pcm,0,pcm.length)!=pcm.length ||
            (n==0 && t.setLoopPoints(0,pcm.length,-1)!=AudioTrack.SUCCESS))
            throw new IllegalStateException("PCM playback unavailable");
        return t;
    }
    private void stopCue() {
        if (lastCue!=0) {
            tracks[lastCue].stop();
            lastCue=0;
        }
    }
    private void releaseAudio() {
        for (int n=0;n<tracks.length;++n) if (tracks[n]!=null) {
            tracks[n].release();
            tracks[n]=null;
        }
        lastCue=0;
        musicPlaying=false;
    }
    private void updateAudio(int cmd) {
        try {
            boolean music=(cmd&1)!=0;
            if (music!=musicPlaying) {
                if (music) track(0).play();
                else tracks[0].pause();
                musicPlaying=music;
            }
            int cue=cmd>>>8;
            if (cue!=0 || (cmd&2)==0) stopCue();
            if (cue!=0) {
                AudioTrack t=track(cue);
                t.setPlaybackHeadPosition(0);
                t.play();
                lastCue=cue;
            }
        } catch (RuntimeException unavailable) {
            releaseAudio();
            noSound();
            saves.flush();
        }
    }
    @Override protected void onDestroy() {
        releaseAudio();
        super.onDestroy();
    }

    private Deck deck;
    private SaveFile saves;

    @Override protected void onCreate(Bundle bundle) {
        super.onCreate(bundle);
        boot((int)System.currentTimeMillis());
        saves = new SaveFile(getFilesDir());
        String warning = saves.load();
        if (warning != null) Toast.makeText(this, warning, Toast.LENGTH_LONG).show();
        deck = new Deck();
        setContentView(deck);
        if (Build.VERSION.SDK_INT >= 33) {
            getOnBackInvokedDispatcher().registerOnBackInvokedCallback(
                android.window.OnBackInvokedDispatcher.PRIORITY_DEFAULT,
                new android.window.OnBackInvokedCallback() {
                    @Override public void onBackInvoked() { back(); }
                });
        }
    }
    private void back() {
        if (!key(5)) finish();
        saves.flush();
        deck.invalidate();
    }
    @Override public void onBackPressed() { back(); }
    @Override protected void onPause() {
        deck.suspend();
        updateAudio(0);
        saves.flush();
        super.onPause();
    }
    @Override protected void onResume() {
        super.onResume();
        deck.running = true;
        deck.invalidate();
    }
    @Override public boolean onKeyDown(int code, KeyEvent event) {
        int command;
        switch (code) {
        case KeyEvent.KEYCODE_DPAD_UP: command=0;break;
        case KeyEvent.KEYCODE_DPAD_DOWN: command=1;break;
        case KeyEvent.KEYCODE_DPAD_LEFT: command=2;break;
        case KeyEvent.KEYCODE_DPAD_RIGHT: command=3;break;
        case KeyEvent.KEYCODE_ENTER: case KeyEvent.KEYCODE_BUTTON_A:
        case KeyEvent.KEYCODE_DPAD_CENTER: case KeyEvent.KEYCODE_SPACE: command=4;break;
        case KeyEvent.KEYCODE_ESCAPE: case KeyEvent.KEYCODE_BUTTON_B: command=5;break;
        case KeyEvent.KEYCODE_X: case KeyEvent.KEYCODE_BUTTON_X: command=6;break;
        case KeyEvent.KEYCODE_Y: case KeyEvent.KEYCODE_BUTTON_Y: command=7;break;
        case KeyEvent.KEYCODE_L: case KeyEvent.KEYCODE_BUTTON_L1: command=10;break;
        case KeyEvent.KEYCODE_P: case KeyEvent.KEYCODE_BUTTON_START: command=8;break;
        default:return super.onKeyDown(code,event);
        }
        if (event.getRepeatCount()==0 || command<4) {
            key(command);
            handleTransfer();
            saves.flush();
            deck.invalidate();
        }
        return true;
    }

    // Use the system file picker. No storage permission, paths supplied by
    // another application, or changes to a live voyage before confirmation.
    private void handleTransfer() {
        final int request=transfer();
        if (picking || request==0) return;
        try {
            if (request==IMPORT || request==EXPORT || request==CSV) {
                Intent intent=new Intent(request==IMPORT?Intent.ACTION_OPEN_DOCUMENT:Intent.ACTION_CREATE_DOCUMENT);
                intent.addCategory(Intent.CATEGORY_OPENABLE);
                intent.setType(request==IMPORT?"*/*":request==CSV?"text/csv":"application/octet-stream");
                intent.putExtra(Intent.EXTRA_LOCAL_ONLY,true);
                if (request==EXPORT) intent.putExtra(Intent.EXTRA_TITLE,"MistHarbor.sav");
                if (request==CSV) intent.putExtra(Intent.EXTRA_TITLE,"MistHarbor-voyages.csv");
                picking=true;
                startActivityForResult(intent,request);
            } else if (request==UNDO) {
                try {
                    byte[] data=SaveFile.readSlot(saves.before);
                    complete(data==null?INVALID:OK,data);
                } catch (java.io.FileNotFoundException missing) { complete(MISSING,null); }
            } else if (request==APPLY) {
                saves.replace(copySlot(false),copySlot(true));
                complete(OK,null);
            }
        } catch (IOException | RuntimeException error) {
            picking=false;
            complete(FAIL,null);
        }
    }
    @Override protected void onActivityResult(int request,int result,Intent data) {
        super.onActivityResult(request,result,data);
        if (!picking || request!=transfer() || (request!=EXPORT && request!=IMPORT && request!=CSV)) return;
        final Uri uri=data==null?null:data.getData();
        if (result!=RESULT_OK || uri==null || !"content".equals(uri.getScheme())) {
            picking=false;
            complete(result==RESULT_CANCELED?CANCEL:FAIL,null);
            deck.invalidate();
            return;
        }
        final byte[] out=request==EXPORT?copySlot(false):request==CSV?table():null;
        // A document provider can be slow. Only access JNI and the preview
        // on the UI thread, ignoring callbacks for a destroyed activity.
        new Thread(new Runnable() {
            @Override public void run() {
                int status=FAIL;
                byte[] input=null;
                try {
                    if (request==IMPORT) {
                        try (InputStream stream=getContentResolver().openInputStream(uri)) {
                            input=SaveFile.bounded(stream);
                            status=input==null?INVALID:OK;
                        }
                    } else if (out!=null) {
                        try (OutputStream stream=getContentResolver().openOutputStream(uri,"wt")) {
                            stream.write(out);
                            stream.flush();
                        }
                        status=OK;
                    }
                } catch (IOException | RuntimeException failed) { status=FAIL; }
                final byte[] bytes=input;
                final int code=status;
                runOnUiThread(new Runnable() {
                    @Override public void run() {
                        if (isFinishing() || isDestroyed() || !picking || request!=transfer()) return;
                        picking=false;
                        complete(code,bytes);
                        deck.invalidate();
                    }
                });
            }
        },"HarborFile").start();
    }

    // Keep an independent undo point. Regular checkpoints may rotate the
    // autosave fallback as soon as the player acts on the new voyage.
    private static final class SaveFile {
        final AtomicFile primary,previous,before;
        byte[] good;
        SaveFile(File dir) {
            primary=new AtomicFile(new File(dir,"voyage.sav"));
            previous=new AtomicFile(new File(dir,"voyage.prev"));
            before=new AtomicFile(new File(dir,"before.sav"));
        }
        static byte[] bounded(InputStream stream) throws IOException {
            if (stream==null) throw new IOException("No stream");
            byte[] b=new byte[SLOT];
            int total=0;
            while (total<b.length) {
                int n=stream.read(b,total,b.length-total);
                if (n<=0) return null;
                total+=n;
            }
            return stream.read()==-1?b:null;
        }
        static byte[] readSlot(AtomicFile file) throws IOException {
            try (InputStream stream=file.openRead()) { return bounded(stream); }
        }
        private boolean read(AtomicFile file) {
            try {
                byte[] b=readSlot(file);
                if (b==null || !restore(b)) return false;
                good=b;
                return true;
            } catch (IOException | RuntimeException failure) { return false; }
        }
        String load() {
            if (read(primary)) return null;
            if (read(previous)) return "已恢复备用存档";
            if (primary.getBaseFile().exists() || previous.getBaseFile().exists())
                return "存档损坏，未能恢复航程";
            return null;
        }
        private static void write(AtomicFile file,byte[] bytes) throws IOException {
            FileOutputStream out=file.startWrite();
            try {
                out.write(bytes);
                file.finishWrite(out);
            } catch (IOException | RuntimeException failure) {
                file.failWrite(out);
                throw failure;
            }
            if (!Arrays.equals(bytes,readSlot(file))) throw new IOException("Checkpoint did not persist");
        }
        void replace(byte[] current,byte[] next) throws IOException {
            if (current==null || next==null) throw new IOException("Invalid checkpoint");
            byte[] prior=null;
            try { prior=readSlot(before); }
            catch (java.io.FileNotFoundException missing) { /* first import */ }
            write(previous,current);
            write(before,current);
            try {
                write(primary,next);
            } catch (IOException | RuntimeException failed) {
                // Normal autosaves can still recover from previous on disk.
                if (prior==null) before.delete();
                else write(before,prior);
                throw failed;
            }
            good=next;
        }
        void flush() {
            byte[] bytes=snapshot();
            if (bytes==null) return;
            try {
                if (good!=null) write(previous,good);
                write(primary,bytes);
                good=bytes;
                saved(true);
            } catch (IOException | RuntimeException failure) { saved(false); }
        }
    }

    private final class Deck extends View {
        static final int W=360;
        final Paint paint=new Paint();
        final Rect target=new Rect(),safe=new Rect();
        int pointer=-1;
        boolean running;
        Bitmap bitmap;
        Deck() {
            super(HarborActivity.this);
            setFocusableInTouchMode(true);
            setBackgroundColor(Color.rgb(7,20,34));
            paint.setFilterBitmap(false);
        }
        @Override public WindowInsets onApplyWindowInsets(WindowInsets insets) {
            if (Build.VERSION.SDK_INT>=30) {
                android.graphics.Insets i=insets.getInsets(
                    WindowInsets.Type.systemBars() | WindowInsets.Type.displayCutout());
                safe.set(i.left,i.top,i.right,i.bottom);
            } else {
                safe.set(insets.getSystemWindowInsetLeft(),insets.getSystemWindowInsetTop(),
                         insets.getSystemWindowInsetRight(),insets.getSystemWindowInsetBottom());
            }
            fit();
            return insets;
        }
        @Override protected void onSizeChanged(int w,int h,int oldW,int oldH) { fit(); }
        private void fit() {
            int w=getWidth()-safe.left-safe.right,h=getHeight()-safe.top-safe.bottom;
            if (w<=0 || h<=0) return;
            cancelDrag();
            int height=resize(Math.round((float)h*W/w));
            if (bitmap==null || height!=bitmap.getHeight())
                bitmap=Bitmap.createBitmap(W,height,Bitmap.Config.ARGB_8888);
            float scale=Math.min((float)w/W,(float)h/height);
            int rw=Math.round(W*scale),rh=Math.round(height*scale);
            int x=safe.left+(w-rw)/2,y=safe.top+(h-rh)/2;
            target.set(x,y,x+rw,y+rh);
            invalidate();
        }
        @Override protected void onDraw(Canvas c) {
            if (bitmap!=null && frame(bitmap,(int)SystemClock.uptimeMillis()))
                c.drawBitmap(bitmap,null,target,paint);
            if (running) {
                if (hasWindowFocus()) updateAudio(sound());
                postInvalidateDelayed(32);
            }
        }
        void cancelDrag() { pointer=-1; touch(3,0,0); }
        void suspend() { running=false;cancelDrag(); }
        @Override public void onWindowFocusChanged(boolean focus) {
            super.onWindowFocusChanged(focus);
            if (!focus) { cancelDrag(); updateAudio(0); }
        }
        private void send(int type,float x,float y) {
            touch(type,(int)Math.floor((x-target.left)*W/target.width()),
                  (int)Math.floor((y-target.top)*bitmap.getHeight()/target.height()));
        }
        @Override public boolean onTouchEvent(MotionEvent e) {
            if (bitmap==null || target.isEmpty()) return false;
            int action=e.getActionMasked(),index=e.getActionIndex();
            if (action==MotionEvent.ACTION_DOWN) {
                pointer=e.getPointerId(0);
                send(0,e.getX(),e.getY());
            } else if (action==MotionEvent.ACTION_CANCEL) {
                cancelDrag();
            } else if (action==MotionEvent.ACTION_MOVE && pointer!=-1) {
                int id=e.findPointerIndex(pointer);
                if (id==-1) cancelDrag();
                else {
                    for (int n=0;n<e.getHistorySize();++n)
                        send(1,e.getHistoricalX(id,n),e.getHistoricalY(id,n));
                    send(1,e.getX(id),e.getY(id));
                }
            } else if ((action==MotionEvent.ACTION_UP || action==MotionEvent.ACTION_POINTER_UP)
                       && e.getPointerId(index)==pointer) {
                send(2,e.getX(index),e.getY(index));
                pointer=-1;
                handleTransfer();
                saves.flush();
            }
            invalidate();
            return true;
        }
    }
}
