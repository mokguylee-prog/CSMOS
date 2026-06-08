# 폰트 자산

- `D2Coding.ttf`: `naver/d2codingfont`의 Naver D2Coding 1.3.2 TrueType 폰트.
- `D2Coding-LICENSE.txt`: D2Coding 프로젝트의 SIL Open Font License 전문.

커널은 부팅 시 TrueType을 파싱하지 않는다. `tools/generate_bitmap_font.py`가
필요한 글리프를 `kernel/src/drivers/framebuffer/font_d2coding.c`로
래스터화한다.
