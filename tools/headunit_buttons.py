"""GD13MY 헤드유닛 앞면 버튼과 핸들 버튼 정의, tkinter 배치.

패킷은 MICOM이 본체로 보내는 [장치, 길이, 기능, 값...] 형식이다.
값은 uComH_New.exe, LibSystem.dll, GDdmedia.exe 디컴파일에서 확인했다.
PACKETS에 없는 버튼은 아직 동작하지 않는 것이며 회색으로만 보인다.
"""
import tkinter as tk

SHOW_NAVI, SHOW_AV = (bytes((0xE0, 2, 0x1A, mode)) for mode in (2, 3))


def source(device):
    """AV 소스를 device로 바꾸고 AV 화면을 띄운다."""
    return [bytes((0xE0, 2, 0x14, device)), SHOW_AV]


USB, BT_MUSIC, AUX, DISC = 0xAD, 0xC9, 0xC0, 0xA1
MAX_VOLUME = 45

# 설정(E0 02 35 01)은 지역 값 때문에 순정이 거부하고, PHONE(E0 02 1A 04)은 블루투스 모듈 응답이 있어야 열린다.
# 여러 묶음이면 누를 때마다 다음 묶음으로 넘어간다.
PACKETS = {
    'fmam': [source(0x81), source(0x82), source(0x71)],  # FM1, FM2, AM
    'dmb': [source(0xB8)],
    'media': [source(device) for device in (USB, BT_MUSIC, AUX, DISC)],
    'position': [[SHOW_NAVI, b'\x60\x02\x1f\x01']],
    'navimenu': [[SHOW_NAVI, b'\x60\x02\x1e\x01']],
    'disp': [[b'\xe0\x01\x3f']],
    'mode': [source(device) for device in (0x81, 0xB8, USB, BT_MUSIC, AUX)],
}
VOLUME_STEPS = {'volume_up': 1, 'volume_down': -1}
LEFT = [('VOL +', 'volume_up'), ('VOL −', 'volume_down'), ('FM/AM', 'fmam'), ('DMB', 'dmb'), ('MEDIA', 'media'),
        ('SEEK ∧', 'seek_up'), ('∨', 'seek_down')]
RIGHT = [('TUNE +', 'tune_up'), ('TUNE −', 'tune_down'), ('현위치', 'position'), ('내비메뉴', 'navimenu'),
         ('PHONE', 'phone'), ('정보', 'info'), ('설정', 'setup')]
TOP = [('⏏', 'eject', 'left'), ('DISP', 'disp', 'right')]
WHEEL = [('VOL +', 'volume_up'), ('VOL −', 'volume_down'), ('∧ 이전곡', 'seek_up'), ('∨ 다음곡', 'seek_down'),
         ('MODE', 'mode'), ('MUTE', 'mute'), ('음성인식', 'voice'), ('통화', 'call'), ('끊기', 'hangup')]


class Presses:
    """버튼 이름을 보낼 패킷 목록으로 바꾼다. 여러 묶음이면 순서대로 돈다."""

    def __init__(self):
        self.turn = {}
        self.volume = 12

    def packets(self, name):
        if name in VOLUME_STEPS:
            self.volume = min(MAX_VOLUME, max(0, self.volume + VOLUME_STEPS[name]))
            return [bytes((0xD0, 2, 0xB1, 0x40 | self.volume))]  # 0x40: 화면에 음량 표시
        groups = PACKETS[name]
        index = self.turn.get(name, 0)
        self.turn[name] = index + 1
        return groups[index % len(groups)]


def _button(parent, text, name, press, width):
    known = name in PACKETS or name in VOLUME_STEPS
    return tk.Button(parent, text=text, width=width, relief='flat', bd=0, font=('Malgun Gothic', 10, 'bold'),
                     bg='#1b1d20', fg='#cfe6ff', activebackground='#33465a', activeforeground='white',
                     disabledforeground='#555b62', state='normal' if known else 'disabled',
                     command=lambda: press(name))


def build(root, press):
    """앞면 틀을 만들고 화면(Canvas)을 넣을 가운데 프레임을 돌려준다."""
    deck = tk.Frame(root, bg='#08090a', padx=6, pady=6)
    deck.pack()
    top = tk.Frame(deck, bg='#08090a')
    top.grid(row=0, column=1, sticky='ew', pady=(0, 5))
    for text, name, side in TOP:
        _button(top, text, name, press, 7).pack(side=side)
    for column, buttons in ((0, LEFT), (2, RIGHT)):
        side = tk.Frame(deck, bg='#08090a')
        side.grid(row=1, column=column, sticky='ns', padx=5)
        for row, (text, name) in enumerate(buttons):
            side.rowconfigure(row, weight=1)
            _button(side, text, name, press, 8).grid(row=row, column=0, sticky='nsew', pady=2)
    screen = tk.Frame(deck, bg='black')
    screen.grid(row=1, column=1)
    wheel = tk.Frame(deck, bg='#08090a')
    wheel.grid(row=2, column=0, columnspan=3, pady=(8, 0))
    tk.Label(wheel, text='핸들', bg='#08090a', fg='#7d8790').pack(side='left', padx=6)
    for text, name in WHEEL:
        _button(wheel, text, name, press, 8).pack(side='left', padx=2, ipady=3)
    return screen
