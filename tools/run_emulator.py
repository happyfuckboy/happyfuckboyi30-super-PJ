"""순정 내비 에뮬레이터 창을 버튼판과 함께 띄운다. 추가 옵션은 그대로 넘긴다."""
import subprocess
import sys
from pathlib import Path

OASIS = Path(__file__).resolve().parents[1] / 'oasis'
OPTIONS = [
    '--disk', 'build/media-full.img', '--micom-display', 'navi', '--assist-navi-start',
    # 자동 보정이 어긋나도 끝난 뒤 정확한 좌표로 덮어써 터치가 맞게 한다.
    '--auto-calibrate', '--assist-touch-calibration',
    '--software-gl-app', 'firmware/extracted/GD13MY/APP/00d12869_GDdNavi.exe',
    '--guest-clock-mhz', '64', '--live-png', '--seconds', '7200',
]

if __name__ == '__main__':
    sys.exit(subprocess.call(['py', '-3.12', 'tools/view_gd13my.py', *OPTIONS, *sys.argv[1:]], cwd=OASIS))
