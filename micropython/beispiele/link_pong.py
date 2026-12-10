# Pong for two PicoBoy Color Plus over the link cable.
#
# Cable: USB-C to USB-C with D+, D- and GND connected, VBUS not.
# Save this file on BOTH devices and start it from the menu (while the
# link runs there is no USB, so it cannot be started from the PC).
# Joystick up/down moves your paddle, B ends the game.
#
# How it works: link.first() is True on exactly one of the two. That
# device plays left, moves the ball and counts the points; it sends
# everything the other one has to draw. The other device plays right
# and only sends where its paddle is.
import pbc
import link
import time

W, H = pbc.WIDTH, pbc.HEIGHT
PADDLE_H = 44
LEFT_X, RIGHT_X = 14, W - 20

pbc.fill(pbc.BLACK)
pbc.text12("Waiting for the other PicoBoy", 30, 130, pbc.WHITE)
link.start()
while not link.connected():
    if pbc.was_pressed_b():
        link.stop()
        raise SystemExit
    time.sleep_ms(50)

me_first = link.first()
my_y = other_y = (H - PADDLE_H) // 2
ball_x, ball_y = W // 2, H // 2
dx, dy = 3, 2
score = [0, 0]
old = None                      # what is on the screen right now

pbc.fill(pbc.BLACK)
while not pbc.was_pressed_b():
    if not link.connected():
        pbc.text12("Connection lost", 68, 130, pbc.RED)
        time.sleep(2)
        break

    # my paddle
    if pbc.pressed_up():
        my_y = max(40, my_y - 4)
    if pbc.pressed_down():
        my_y = min(H - 40 - PADDLE_H, my_y + 4)

    got = link.get()
    if me_first:
        if got is not None:
            other_y = got[0]
        ball_x += dx
        ball_y += dy
        if ball_y < 6 or ball_y > H - 12:
            dy = -dy
        if dx < 0 and LEFT_X <= ball_x <= LEFT_X + 6 and my_y - 6 <= ball_y <= my_y + PADDLE_H:
            dx = -dx
            pbc.tone(880, 30)
        if dx > 0 and RIGHT_X - 6 <= ball_x <= RIGHT_X and other_y - 6 <= ball_y <= other_y + PADDLE_H:
            dx = -dx
            pbc.tone(880, 30)
        if ball_x < 0 or ball_x > W - 6:
            score[0 if ball_x > 0 else 1] += 1
            ball_x, ball_y = W // 2, H // 2
            dx = -dx
            pbc.tone(220, 150)
        link.send((my_y, ball_x, ball_y, score[0], score[1]))
        left_y, right_y = my_y, other_y
    else:
        if got is not None and len(got) == 5:
            other_y, ball_x, ball_y, score[0], score[1] = got
        link.send((my_y,))
        left_y, right_y = other_y, my_y

    # draw: wipe what moved, then paint the new picture
    new = (left_y, right_y, ball_x, ball_y, score[0], score[1])
    if old is not None:
        if old[0] != new[0]:
            pbc.fill_rect(LEFT_X, old[0], 6, PADDLE_H, pbc.BLACK)
        if old[1] != new[1]:
            pbc.fill_rect(RIGHT_X, old[1], 6, PADDLE_H, pbc.BLACK)
        pbc.fill_rect(old[2], old[3], 6, 6, pbc.BLACK)
    pbc.fill_rect(LEFT_X, left_y, 6, PADDLE_H, pbc.GREEN if me_first else pbc.WHITE)
    pbc.fill_rect(RIGHT_X, right_y, 6, PADDLE_H, pbc.WHITE if me_first else pbc.GREEN)
    pbc.fill_rect(ball_x, ball_y, 6, 6, pbc.YELLOW)
    if old is None or old[4:] != new[4:]:
        pbc.text18("%d : %d" % (score[0], score[1]), 96, 12, pbc.WHITE, pbc.BLACK)
    old = new
    time.sleep_ms(20)

link.stop()
