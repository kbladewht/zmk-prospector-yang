corne_left 23 灯 RGB 底灯灯效：ZMK 原生 4 种 + 23 种 QMK RGB Matrix 效果，共 27 种。

索引 0-3 是 ZMK 原生的 SOLID / BREATHE / SPECTRUM / SWIRL；索引 4-26 是下面的 QMK 效果，
顺序与 effects.h 中 corne_effects[] 一致：

4. BREATHING
5. BAND_PINWHEEL_SAT
6. BAND_PINWHEEL_VAL
7. BAND_SAT
8. BAND_SPIRAL_SAT
9. BAND_SPIRAL_VAL
10. BAND_VAL
11. CYCLE_ALL
12. CYCLE_LEFT_RIGHT
13. CYCLE_OUT_IN
14. CYCLE_OUT_IN_DUAL
15. CYCLE_PINWHEEL
16. CYCLE_SPIRAL
17. CYCLE_UP_DOWN
18. DUAL_BEACON
19. GRADIENT_LEFT_RIGHT
20. GRADIENT_UP_DOWN
21. HUE_BREATHING
22. HUE_PENDULUM
23. HUE_WAVE
24. RAINBOW_BEACON
25. RAINBOW_MOVING_CHEVRON
26. RAINBOW_PINWHEELS

上游 QMK 8252b6309752f0be6882c387e15989ba51323d8f，quantum/rgb_matrix/animations；
原始效果与 runner 放在 qmk/，许可证见 qmk/LICENSE。

matrix.h 是 23 灯适配层（灯坐标、HSV/RGB 转换），corne-l.sh 构建时通过
scripts/patch-zmk-rgb.py 临时接入 workspace 的 ZMK rgb_underglow.c，构建结束后自动恢复。
LOWR 层 `&rgb_ug RGB_EFF` / `RGB_EFR` 可循环切换这 27 种效果。
