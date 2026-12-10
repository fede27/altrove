// Dark theme in the reference's colours (plum night, ink, pearl), with the accent taken from the
// current scene (ARCHITECTURE §8.3, §9.5). Barlow for text, Barlow Condensed for titles.

import 'package:flutter/material.dart';

class AltColors {
  static const bg = Color(0xFF0D0A14);
  static const panel = Color(0xFF15111E);
  static const line = Color(0xFF2C2538);
  static const ink = Color(0xFFECE8F2);
  static const mute = Color(0xFFA9A2B8);
  static const rose = Color(0xFFFF6FA8);
  static const pearl = Color(0xFFB9C3CF);
  static const field = Color(0xFF0F0C17);
}

const String condensed = 'Barlow Condensed';

TextStyle titleStyle(double size, {FontWeight weight = FontWeight.w500, Color color = AltColors.ink}) =>
    TextStyle(fontFamily: condensed, fontSize: size, fontWeight: weight, height: 1.15, color: color);

ThemeData altroveTheme(Color accent) {
  final scheme = ColorScheme.fromSeed(
    seedColor: accent,
    brightness: Brightness.dark,
    surface: AltColors.panel,
    onSurface: AltColors.ink,
    onSurfaceVariant: AltColors.mute,
    outline: AltColors.line,
    outlineVariant: AltColors.line,
  ).copyWith(primary: accent, onPrimary: AltColors.panel);
  final base = ThemeData(useMaterial3: true, colorScheme: scheme, fontFamily: 'Barlow', scaffoldBackgroundColor: AltColors.bg);
  return base.copyWith(
    textTheme: base.textTheme.apply(bodyColor: AltColors.ink, displayColor: AltColors.ink),
    sliderTheme: SliderThemeData(
      trackHeight: 3,
      activeTrackColor: accent,
      inactiveTrackColor: AltColors.line,
      thumbColor: AltColors.ink,
      overlayColor: accent.withValues(alpha: .16),
      thumbShape: const RoundSliderThumbShape(enabledThumbRadius: 10),
      overlayShape: const RoundSliderOverlayShape(overlayRadius: 24),
      trackShape: const RoundedRectSliderTrackShape(),
    ),
    switchTheme: SwitchThemeData(
      thumbColor: WidgetStateProperty.all(AltColors.ink),
      trackColor: WidgetStateProperty.resolveWith((s) => s.contains(WidgetState.selected) ? accent : AltColors.line),
      trackOutlineColor: WidgetStateProperty.all(Colors.transparent),
    ),
    snackBarTheme: const SnackBarThemeData(behavior: SnackBarBehavior.floating),
  );
}
