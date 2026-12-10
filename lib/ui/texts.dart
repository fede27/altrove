// UI texts that the reference builds from data: status line (stMode/stTime: L283, L808-L809,
// L839, L852, L857, L872, L890), card subtitles (L882-L883), tape wear label (L368), mute toasts
// (L1213, L1218), escName (L467) and the lo-fi stations (L236).

import 'dart:math' as math;

import 'package:altrove_engine/altrove_engine.dart';

import '../core/js_math.dart';
import '../engine_hub.dart';
import '../gen/ref_tables.g.dart';
import '../l10n/app_localizations.dart';

/// nm(env, k) (L253): the display name of a parameter.
String paramName(AppLocalizations l, String env, String? key) {
  if (key == 'age') return l.tapeWear;
  if (key == 'axis') return envAxis(l, env);
  return sliderText(l, env, key ?? '').$1;
}

String noteName(AppLocalizations l, int pc) => switch (pc) {
      0 => l.note0,
      1 => l.note1,
      2 => l.note2,
      3 => l.note3,
      4 => l.note4,
      5 => l.note5,
      6 => l.note6,
      7 => l.note7,
      8 => l.note8,
      9 => l.note9,
      10 => l.note10,
      _ => l.note11,
    };

String escherModeName(AppLocalizations l, int i) => switch (i) {
      0 => l.escherMode0,
      1 => l.escherMode1,
      2 => l.escherMode2,
      3 => l.escherMode3,
      4 => l.escherMode4,
      5 => l.escherMode5,
      _ => l.escherMode6,
    };

/// escName() (L467): tonic and mode of the strange loop.
String escName(AppLocalizations l, EngineSnapshot s) => '${noteName(l, s.escPc)} ${escherModeName(l, s.escMode)}';

/// The mode shown by "Ora: …" (L283): escName in the strange loop, mode.n elsewhere.
String modeLabel(AppLocalizations l, String env, EngineSnapshot s) => env == 'escher' ? escName(l, s) : modeName(l, env, s.modeIndex);

/// stn(d) (L236): the station of a lo-fi depth.
int station(double d) => d < .14 ? 0 : d < .38 ? 1 : d < .62 ? 2 : d < .86 ? 3 : 4;

const _secKeys = ['intro', 'A1', 'A2', 'B', 'C', 'drop', 'brk'];

/// The status line's left part (stMode).
String statusMode(AppLocalizations l, EngineHub hub) {
  final env = hub.envKey, s = hub.snap, name = envName(l, env);
  switch (env) {
    case 'lofi':  // L808
      final d = s.params[0];
      final parts = [name, stationName(l, station(d))];
      if (s.playing && s.loSec >= 0 && d < .5) parts.add(sectionName(l, _secKeys[s.loSec]));
      parts.add(l.bpm(jsRound(76 - 28 * d).toInt()));
      return parts.join(' · ');
    case 'escher':  // L839
      final x = s.params[0], dir = x < .42 ? -1 : x > .58 ? 1 : 0;
      return [name, escName(l, s), dir < 0 ? l.escherStairDown : dir > 0 ? l.escherStairUp : l.escherStairStill].join(' · ');
    case 'mandala':  // L852
      final allowed = 1 + jsRound(s.params[12] * 5).toInt(), axes = 4 + jsRound(s.params[15] * 8).toInt();
      return [name, l.mandalaRings(math.min(s.mRevealed, allowed), allowed), l.mandalaAxes(axes)].join(' · ');
    case 'solaris':  // L857
      final x = s.params[0];
      final day = x < .35 ? l.solarisRedDay : x > .65 ? l.solarisBlueDay : l.solarisDusk;
      final mood = s.attn > .55 ? l.solarisWatches : s.attn > .25 ? l.solarisListens : l.solarisDreams;
      return [name, day, mood].join(' · ');
    default:
      return l.statusMode(name, modeLabel(l, env, s));
  }
}

/// The status line's right part (stTime).
String statusTime(AppLocalizations l, EngineHub hub, {required bool everStarted}) {
  final s = hub.snap;
  if (hub.envKey == 'lofi') {  // L809
    if (!s.playing) return everStarted ? l.paused : l.waiting;
    final d = s.params[0];
    if (d >= .975) return l.inTide;
    if (s.loHold) return l.descentPaused;
    return s.desc != 0 ? l.tideIn(fmtTime((.98 - d) * s.desc * 60)) : l.descentStopped;
  }
  if (s.playing || s.ended) {
    if (s.session > 0) return l.timeLeft(fmtTime(s.session * 60 - s.elapsed));
    return hub.envKey == 'mare' ? l.atSeaFor(fmtTime(s.elapsed)) : l.flyingFor(fmtTime(s.elapsed));
  }
  return everStarted ? l.paused : l.waiting;
}

String tapeWearLabel(AppLocalizations l, double age) =>
    age < .15 ? l.tapeNew : age < .45 ? l.tapeSomePasses : age < .75 ? l.tapeWorn : l.tapeMemory;

/// The card's subtitle (L882-L883).
String cardSub(AppLocalizations l, String env, int index, int dir) {
  if (dir == 0) {
    if (env == 'mandala') return l.cardRhythmTurns;
    if (env == 'lofi') return l.cardMelodyChanges;
    return l.cardNoteChanges;
  }
  final key = envCards[env]![index].$1;
  final name = paramName(l, env, key);
  return dir > 0 ? l.cardRises(name) : l.cardFalls(name);
}

String sessionEndText(AppLocalizations l, String env) => switch (env) {
      'terminal' => l.sessionEndTerminal,
      'mare' => l.sessionEndMare,
      'solaris' => l.sessionEndSolaris,
      'mandala' => l.sessionEndMandala,
      'giardino' => l.sessionEndGiardino,
      'escher' => l.sessionEndEscher,
      _ => l.sessionEndLofi,
    };

String muteText(AppLocalizations l, String env, int n, bool nowMuted) => switch (env) {
      'mare' => nowMuted ? l.muteMareOff(n) : l.muteMareOn(n),
      'solaris' => nowMuted ? l.muteSolarisOff(n) : l.muteSolarisOn(n),
      'giardino' => nowMuted ? l.muteGiardinoOff(n) : l.muteGiardinoOn(n),
      'mandala' => nowMuted ? l.ringOff(n) : l.ringOn(n),
      _ => nowMuted ? l.muteTerminalOff(n) : l.muteTerminalOn(n),
    };

/// The card of a returning memory (L858): "Torna un ricordo: «word»" and how much it changed.
(String, String) guestCard(AppLocalizations l, String word, int bucket) =>
    (l.guestReturns(word), bucket == 0 ? l.guestIntact : bucket == 1 ? l.guestDifferent : l.guestUnrecognisable);
