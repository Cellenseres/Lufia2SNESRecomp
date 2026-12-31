package com.cellenseres.lufia2recomp;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.RectF;
import android.graphics.Typeface;
import android.view.HapticFeedbackConstants;
import android.view.MotionEvent;
import android.view.View;

/** On-screen SNES pad. Every finger is tracked on its own and may slide between buttons. */
final class TouchControls extends View {
    private static final int B = 0x001, Y = 0x002, SELECT = 0x004, START = 0x008;
    private static final int UP = 0x010, DOWN = 0x020, LEFT = 0x040, RIGHT = 0x080;
    private static final int A = 0x100, X = 0x200, L = 0x400, R = 0x800;
    private static final int TURBO = 0x10000, MENU = 0x20000;

    private static final class Button {
        final int mask;
        final String label;
        final RectF area = new RectF();

        Button(int mask, String label) {
            this.mask = mask;
            this.label = label;
        }
    }

    private final Button[] buttons = {
        new Button(A, "A"), new Button(B, "B"), new Button(X, "X"), new Button(Y, "Y"),
        new Button(L, "L"), new Button(R, "R"),
        new Button(SELECT, "SELECT"), new Button(START, "START"),
        new Button(MENU, "\u2261"), new Button(TURBO, "\u00bb"),
    };
    private final Paint fill = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint line = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint text = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final float dp;
    private float padX, padY, padRadius;
    private int held;
    private boolean hidden;

    TouchControls(Context context) {
        super(context);
        dp = getResources().getDisplayMetrics().density;
        line.setStyle(Paint.Style.STROKE);
        line.setStrokeWidth(1.5f * dp);
        line.setColor(0x80ffffff);
        text.setColor(0xb0ffffff);
        text.setTextAlign(Paint.Align.CENTER);
        text.setTypeface(Typeface.DEFAULT_BOLD);
        // The game surface has to keep the key focus.
        setFocusable(false);
    }

    @Override
    protected void onSizeChanged(int width, int height, int oldWidth, int oldHeight) {
        // Small screens get smaller controls, large ones keep a comfortable size.
        float unit = Math.min(dp, Math.min(width / 640f, height / 340f));
        float margin = 28 * unit;

        padRadius = 74 * unit;
        padX = margin + padRadius;
        padY = height - margin - padRadius;

        float radius = 29 * unit;
        float spread = 50 * unit;
        float faceX = width - margin - spread - radius;
        float faceY = height - margin - spread - radius;
        circle(0, faceX + spread, faceY, radius);
        circle(1, faceX, faceY + spread, radius);
        circle(2, faceX, faceY - spread, radius);
        circle(3, faceX - spread, faceY, radius);

        float shoulderY = margin * 0.6f;
        box(4, margin, shoulderY, 92 * unit, 42 * unit);
        box(5, width - margin - 92 * unit, shoulderY, 92 * unit, 42 * unit);

        float lowY = height - 38 * unit;
        box(6, width / 2f - 84 * unit, lowY, 74 * unit, 28 * unit);
        box(7, width / 2f + 10 * unit, lowY, 74 * unit, 28 * unit);
        box(8, margin + 108 * unit, shoulderY, 42 * unit, 42 * unit);
        box(9, width - margin - 150 * unit, shoulderY, 42 * unit, 42 * unit);
    }

    private void circle(int index, float x, float y, float radius) {
        buttons[index].area.set(x - radius, y - radius, x + radius, y + radius);
    }

    private void box(int index, float x, float y, float width, float height) {
        buttons[index].area.set(x, y, x + width, y + height);
    }

    private int hit(float x, float y) {
        float dx = x - padX;
        float dy = y - padY;
        float distance = (float) Math.hypot(dx, dy);
        if (distance < padRadius * 1.35f) {
            if (distance < padRadius * 0.2f)
                return 0;
            // 0.38 is about sin(22.5 degrees): eight equal sectors.
            int mask = 0;
            if (dx < -0.38f * distance) mask |= LEFT;
            if (dx > 0.38f * distance) mask |= RIGHT;
            if (dy < -0.38f * distance) mask |= UP;
            if (dy > 0.38f * distance) mask |= DOWN;
            return mask;
        }
        float slack = 6 * dp;
        for (Button button : buttons) {
            RectF area = button.area;
            if (x > area.left - slack && x < area.right + slack
                    && y > area.top - slack && y < area.bottom + slack)
                return button.mask;
        }
        return 0;
    }

    @Override
    public boolean onTouchEvent(MotionEvent event) {
        int action = event.getActionMasked();
        int mask = 0;
        if (action != MotionEvent.ACTION_CANCEL && action != MotionEvent.ACTION_UP) {
            int lifted = action == MotionEvent.ACTION_POINTER_UP ? event.getActionIndex() : -1;
            for (int i = 0; i < event.getPointerCount(); ++i)
                if (i != lifted)
                    mask |= hit(event.getX(i), event.getY(i));
        }
        if (hidden) {
            hidden = false;
            invalidate();
        }
        update(mask);
        return true;
    }

    private void update(int mask) {
        if (mask == held)
            return;
        int pressed = mask & ~held;
        held = mask;
        if (pressed != 0)
            performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY);
        if ((pressed & MENU) != 0)
            GameActivity.nativeMenuTap();
        GameActivity.nativeSetTurbo((mask & TURBO) != 0);
        GameActivity.nativeSetButtons(mask & 0xfff);
        invalidate();
    }

    void release() {
        update(0);
    }

    /** A controller is in use. The next touch brings the controls back. */
    void hide() {
        if (hidden)
            return;
        release();
        hidden = true;
        invalidate();
    }

    @Override
    protected void onDraw(Canvas canvas) {
        if (hidden)
            return;
        fill.setColor(0x30000000);
        canvas.drawCircle(padX, padY, padRadius, fill);
        canvas.drawCircle(padX, padY, padRadius, line);
        text.setTextSize(padRadius * 0.34f);
        arrow(canvas, UP, 0, -1, "\u25b2");
        arrow(canvas, DOWN, 0, 1, "\u25bc");
        arrow(canvas, LEFT, -1, 0, "\u25c0");
        arrow(canvas, RIGHT, 1, 0, "\u25b6");
        for (Button button : buttons) {
            RectF area = button.area;
            float corner = area.height() / 2;
            fill.setColor((held & button.mask) != 0 ? 0x90ffffff : 0x30000000);
            canvas.drawRoundRect(area, corner, corner, fill);
            canvas.drawRoundRect(area, corner, corner, line);
            text.setTextSize(area.height() * (button.label.length() > 1 ? 0.45f : 0.5f));
            label(canvas, button.label, area.centerX(), area.centerY());
        }
    }

    private void arrow(Canvas canvas, int mask, int x, int y, String symbol) {
        float centerX = padX + x * padRadius * 0.64f;
        float centerY = padY + y * padRadius * 0.64f;
        if ((held & mask) != 0) {
            fill.setColor(0x90ffffff);
            canvas.drawCircle(centerX, centerY, padRadius * 0.3f, fill);
        }
        label(canvas, symbol, centerX, centerY);
    }

    private void label(Canvas canvas, String label, float x, float y) {
        canvas.drawText(label, x, y - (text.ascent() + text.descent()) / 2, text);
    }
}
