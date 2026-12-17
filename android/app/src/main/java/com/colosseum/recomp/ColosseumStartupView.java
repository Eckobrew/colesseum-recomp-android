package com.colosseum.recomp;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.Typeface;
import android.view.View;

/** Full-screen P*DA hardware/LCD layout, shared by disc and renderer preparation. */
public final class ColosseumStartupView extends View {
    private final Paint ink = new Paint(Paint.ANTI_ALIAS_FLAG);
    private static final int GREEN = Color.rgb(52, 238, 18);
    private static final int WHITE = Color.rgb(242, 244, 229);
    private static final int METAL = Color.rgb(97, 99, 89);
    private static final int EDGE = Color.rgb(165, 168, 147);
    private final Typeface face = Typeface.create("sans-serif", Typeface.BOLD);
    private String message = "Starting game...";
    private int percent = -1;
    public ColosseumStartupView(Context context) {
        super(context); setClickable(true); setBackgroundColor(Color.rgb(2, 17, 4));
        setContentDescription("PDA game preparation");
    }
    public void update(String text, int value) {
        message = text; percent = value;
        setContentDescription(text + (value >= 0 ? " " + value + " percent" : ""));
        invalidate();
    }
    private void rect(Canvas c, float l, float t, float r, float b, int color) {
        ink.setStyle(Paint.Style.FILL); ink.setColor(color); c.drawRect(l,t,r,b,ink);
    }
    private void line(Canvas c,float l,float t,float r,float b,int color,float width) {
        ink.setStyle(Paint.Style.STROKE); ink.setColor(color); ink.setStrokeWidth(width); c.drawLine(l,t,r,b,ink);
    }
    private void text(Canvas c,String value,float x,float y,float size,int color) {
        ink.setStyle(Paint.Style.FILL); ink.setColor(color); ink.setTypeface(face); ink.setTextSize(size);
        c.drawText(value,x,y,ink);
    }
    private void frame(Canvas c,float x,float y,float w,float h,float s) {
        float cut=Math.min(12*s,h*.4f);
        Path p=new Path();p.moveTo(x+cut,y);p.lineTo(x+w-cut,y);p.lineTo(x+w,y+cut);
        p.lineTo(x+w,y+h-cut);p.lineTo(x+w-cut,y+h);p.lineTo(x+cut,y+h);p.lineTo(x,y+h-cut);
        p.lineTo(x,y+cut);p.close();
        ink.setStyle(Paint.Style.FILL);ink.setColor(METAL);c.drawPath(p,ink);
        ink.setStyle(Paint.Style.STROKE);ink.setColor(Color.rgb(24,28,24));ink.setStrokeWidth(4*s);c.drawPath(p,ink);
        ink.setColor(EDGE);ink.setStrokeWidth(1.2f*s);c.drawPath(p,ink);
        for(float sy=y+3*s;sy<y+h-3*s;sy+=2*s)
            line(c,x+cut,sy,x+w-cut,sy,Color.argb(22,190,198,180),s*.5f);
        for(float sx:new float[]{x+10*s,x+w-10*s}) for(float sy:new float[]{y+10*s,y+h-10*s}) {
            ink.setStyle(Paint.Style.FILL);ink.setColor(Color.rgb(35,37,31));c.drawCircle(sx,sy,3*s,ink);
            line(c,sx-2*s,sy,sx+2*s,sy,EDGE,s);
        }
    }
    @Override protected void onDraw(Canvas c) {
        super.onDraw(c);
        float w=getWidth(),h=getHeight(),s=h/360f;
        if(w<=0 || h<=0)return;
        rect(c,0,0,w,h,Color.rgb(2,17,4));
        for(float y=0;y<h;y+=3*s) line(c,0,y,w,y,Color.rgb(22,48,24),s);
        // Black horizontal ribs and vented gunmetal plates, like the P*DA casing.
        rect(c,0,0,w,18*s,Color.rgb(20,22,18));
        for(int n=1;n<4;n++) line(c,0,n*4*s,w,n*4*s,Color.rgb(58,61,52),s);
        frame(c,0,15*s,w,48*s,s);
        rect(c,28*s,22*s,w-12*s,53*s,Color.rgb(2,18,2));
        line(c,28*s,22*s,w-12*s,22*s,EDGE,s);
        text(c,"P★DA",34*s,45*s,23*s,GREEN);
        text(c,"COLOSSEUM",w-155*s,43*s,17*s,WHITE);
        frame(c,w*.32f,0,w*.68f,18*s,s);
        frame(c,0,h-22*s,w,22*s,s);
        for(int row=0;row<2;row++) for(int i=0;i<12;i++) {
            ink.setStyle(Paint.Style.FILL);ink.setColor(Color.rgb(27,32,27));
            c.drawCircle(w*.46f+i*8*s+row*3*s,5*s+row*8*s,2.4f*s,ink);
            c.drawCircle(w*.46f+i*8*s+row*3*s,h-16*s+row*8*s,2.4f*s,ink);
        }
        for(float x=w*.35f;x<w*.65f;x+=10*s) rect(c,x,h-15*s,x+5*s,h-10*s,Color.rgb(28,31,24));
        // Left navigation and the right-hand information plate follow the game layout.
        text(c,"Game data",50*s,h*.39f,22*s,WHITE);
        text(c,"Graphics",50*s,h*.55f,22*s,WHITE);
        text(c,"Start game",50*s,h*.71f,22*s,WHITE);
        float selected=message.contains("game data")?h*.39f:message.contains("raphics")?h*.55f:h*.71f;
        Path cursor=new Path();cursor.moveTo(w*.34f-15*s,selected-7*s);
        cursor.lineTo(w*.34f,selected-17*s);cursor.lineTo(w*.34f,selected+3*s);cursor.close();
        ink.setStyle(Paint.Style.FILL);ink.setColor(GREEN);c.drawPath(cursor,ink);
        float x=w*.41f,y=h*.27f,pw=w*.55f,ph=h*.53f;
        frame(c,x,y,pw,ph,s);
        frame(c,x-3*s,y-4*s,38*s,15*s,s);
        for(int i=0;i<6;i++) {
            float fin=x+pw-62*s+i*7*s;
            line(c,fin,y-2*s,fin,y+8*s,Color.rgb(199,207,189),2*s);
            line(c,fin+2*s,y-2*s,fin+2*s,y+8*s,Color.rgb(32,38,32),s);
        }
        rect(c,x+9*s,y+12*s,x+pw-9*s,y+ph-12*s,Color.rgb(2,22,17));
        text(c,"Pokémon Colosseum",x+22*s,y+45*s,20*s,GREEN);
        float labelSize=18*s;
        ink.setTypeface(face);ink.setTextSize(labelSize);
        while(ink.measureText(message)>pw-44*s && labelSize>11*s) {labelSize-=s;ink.setTextSize(labelSize);}
        text(c,message,x+22*s,y+85*s,labelSize,WHITE);
        float by=y+ph-49*s,bw=pw-44*s;
        rect(c,x+22*s,by,x+22*s+bw,by+15*s,Color.rgb(47,62,38));
        if(percent>=0) {
            rect(c,x+24*s,by+2*s,x+24*s+(bw-4*s)*Math.min(100,percent)/100f,by+13*s,GREEN);
            text(c,percent+"%",x+22*s,y+ph-14*s,15*s,WHITE);
        } else {
            float phase=(android.os.SystemClock.uptimeMillis()%1600)/1600f;
            float start=(bw*.75f)*phase;
            rect(c,x+24*s+start,by+2*s,x+24*s+start+bw*.22f,by+13*s,GREEN);
            postInvalidateDelayed(40);
        }
    }
}
