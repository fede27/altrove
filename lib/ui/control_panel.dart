// The full controls (the web's .panel, L54-L130), shown in the bottom sheet or the tablet side
// panel. Sections in the web's order (ARCHITECTURE §9.3); every control sends the same command as
// the reference's listener (L911-L936) and pokes the scene (L937).

import 'package:flutter/material.dart';

import '../engine_hub.dart';
import '../gen/ref_tables.g.dart';
import '../l10n/app_localizations.dart';
import 'controls.dart';
import 'texts.dart';
import 'theme.dart';

abstract class ShellActions {
  void togglePlay();
  void zen();
  void submitSeed(String seed);
  void setDragging(bool dragging);
  void switchEnv(int env);
  void setDesc(int minutes);
}

class ControlPanel extends StatefulWidget {
  const ControlPanel({super.key, required this.hub, required this.actions, required this.accent, this.scrollController});

  final EngineHub hub;
  final ShellActions actions;
  final Color accent;
  final ScrollController? scrollController;

  @override
  State<ControlPanel> createState() => _ControlPanelState();
}

class _ControlPanelState extends State<ControlPanel> {
  late final TextEditingController _seed = TextEditingController(text: widget.hub.seedText());
  int _seedEnv = -1;

  @override
  void dispose() {
    _seed.dispose();
    super.dispose();
  }

  EngineHub get hub => widget.hub;

  void _set(String key, double v) {
    hub.setParam(key, v);
    hub.poke();
  }

  @override
  Widget build(BuildContext context) {
    final l = AppLocalizations.of(context);
    return ListenableBuilder(
      listenable: hub,
      builder: (context, _) {
        final s = hub.snap, env = hub.envKey, accent = widget.accent;
        if (_seedEnv != s.env) {
          _seedEnv = s.env;
          _seed.text = hub.seedText();  // renderEnv(): $('#seed').value = P.seed
        }
        final ends = envEnds(l, env);
        return ListView(
          controller: widget.scrollController,
          padding: const EdgeInsets.fromLTRB(22, 4, 22, 32),
          children: [
            // Environments (#envs, L55): quick access, besides the swipe.
            Padding(
              padding: const EdgeInsets.only(bottom: 16),
              child: Semantics(
                label: l.environmentTitle,
                child: _Grid(spanLast: true, children: [
                  for (var i = 0; i < envKeys.length; i++)
                    ChoiceTile(
                      label: envName(l, envKeys[i]),
                      selected: i == s.env,
                      accent: accent,
                      align: Alignment.centerLeft,
                      onTap: () {
                        hub.poke();
                        widget.actions.switchEnv(i);
                      },
                    ),
                ]),
              ),
            ),
            Text(envName(l, env), style: titleStyle(36)),
            Padding(
              padding: const EdgeInsets.only(top: 6, bottom: 18),
              child: Text(envSub(l, env), style: const TextStyle(fontSize: 15, color: AltColors.mute)),
            ),
            // Play + volume.
            SheetSection(children: [
              Row(children: [
                PlayButton(playing: s.playing, onPressed: widget.actions.togglePlay, accent: accent, size: 48, label: s.playing ? l.pause : l.play),
                const SizedBox(width: 14),
                Expanded(
                  child: Column(crossAxisAlignment: CrossAxisAlignment.stretch, children: [
                    LabelRow(l.volume),
                    EngineSlider(
                      value: s.vol,
                      semanticLabel: l.volume,
                      onDragging: widget.actions.setDragging,
                      onChanged: (v) {
                        hub.setVolume(v);
                        hub.poke();
                      },
                    ),
                  ]),
                ),
              ]),
            ]),
            // Seed.
            SheetSection(title: l.seedTitle, children: [
              Row(children: [
                Expanded(
                  child: TextField(
                    controller: _seed,
                    maxLength: 40,
                    textInputAction: TextInputAction.go,
                    decoration: InputDecoration(
                      labelText: l.seedLabel,
                      counterText: '',
                      filled: true,
                      fillColor: AltColors.field,
                      isDense: true,
                      border: const OutlineInputBorder(borderRadius: BorderRadius.all(Radius.circular(8))),
                      enabledBorder: const OutlineInputBorder(
                          borderRadius: BorderRadius.all(Radius.circular(8)), borderSide: BorderSide(color: AltColors.line)),
                    ),
                    onSubmitted: _submitSeed,
                    onChanged: (_) => hub.poke(),
                  ),
                ),
                const SizedBox(width: 8),
                OutlinedButton(
                  style: OutlinedButton.styleFrom(
                    minimumSize: const Size(64, 48),
                    shape: RoundedRectangleBorder(borderRadius: BorderRadius.circular(8)),
                    side: const BorderSide(color: Color(0xFF4A4058)),
                    foregroundColor: AltColors.ink,
                  ),
                  onPressed: () => _submitSeed(_seed.text),
                  child: Text(l.seedButton),
                ),
              ]),
              Padding(
                padding: const EdgeInsets.only(top: 8),
                child: Text(l.modeNow(modeLabel(l, env, s)), style: const TextStyle(fontSize: 14, color: AltColors.mute)),
              ),
              Padding(
                padding: const EdgeInsets.only(top: 10),
                child: Text(l.seedNote, style: const TextStyle(fontSize: 13, color: AltColors.mute)),
              ),
            ]),
            // Axis.
            SheetSection(title: envAxis(l, env), children: [
              EngineSlider(
                value: hub.param('axis'),
                gradient: [AltColors.pearl, accent],
                ticks: env == 'lofi' ? stationEdges : null,
                semanticLabel: envAxis(l, env),
                onDragging: widget.actions.setDragging,
                onChanged: (v) => _set('axis', v),
              ),
              EndsRow(ends.$1, ends.$2),
            ]),
            // Descent (lo-fi only, #descSec)
            if (env == 'lofi')
              SheetSection(title: l.descentTitle, children: [
                Segments<int>(
                  values: const [0, 20, 45, 90],
                  labels: [l.descentStop, l.minutes(20), l.minutes(45), l.minutes(90)],
                  selected: s.desc,
                  accent: accent,
                  onSelect: (m) {
                    hub.poke();
                    widget.actions.setDesc(m);
                  },
                ),
                Padding(
                  padding: const EdgeInsets.only(top: 10),
                  child: Text(l.descentNote, style: const TextStyle(fontSize: 13, color: AltColors.mute)),
                ),
              ]),
            // Atmosphere.
            SheetSection(title: l.atmosphereTitle, children: [
              for (final k in envSliders[env]!) ...[
                LabelRow(sliderText(l, env, k).$1, sliderText(l, env, k).$2),
                EngineSlider(
                  value: hub.param(k),
                  semanticLabel: sliderText(l, env, k).$1,
                  onDragging: widget.actions.setDragging,
                  onChanged: (v) => _set(k, v),
                ),
              ],
              if (env == 'solaris')
                SwitchRow(label: l.solarisCycle, value: s.cycle, onChanged: (v) {
                  hub.setCycle(v);
                  hub.poke();
                }),
              if (env == 'mandala')
                Padding(
                  padding: const EdgeInsets.only(top: 10),
                  child: Align(
                    alignment: Alignment.centerLeft,
                    child: OutlinedButton(
                      style: OutlinedButton.styleFrom(
                        minimumSize: const Size(0, 48),
                        shape: RoundedRectangleBorder(borderRadius: BorderRadius.circular(8)),
                        side: const BorderSide(color: Color(0xFF4A4058)),
                        foregroundColor: AltColors.ink,
                      ),
                      onPressed: s.blowStart != 0
                          ? null
                          : () {
                              hub.poke();
                              hub.blow();
                            },
                      child: Text(l.mandalaBlow),
                    ),
                  ),
                ),
            ]),
            // Tape.
            SheetSection(title: l.tapeTitle, children: [
              LabelRow(l.tapeWear, tapeWearLabel(l, s.age)),
              EngineSlider(
                value: s.age,
                semanticLabel: l.tapeWear,
                onDragging: widget.actions.setDragging,
                onChanged: (v) {
                  hub.setAge(v);
                  hub.poke();
                },
              ),
              SwitchRow(label: l.tapeAging, value: s.aging, onChanged: (v) {
                hub.setAging(v);
                hub.poke();
              }),
            ]),
            // Session (not lo-fi).
            if (env != 'lofi')
              SheetSection(title: l.sessionTitle, children: [
                Segments<int>(
                  values: const [25, 50, 90, 0],
                  labels: [l.minutes(25), l.minutes(50), l.minutes(90), l.sessionEndless],
                  selected: s.session,
                  accent: accent,
                  onSelect: (m) {
                    hub.setSession(m);
                    hub.poke();
                  },
                ),
                Padding(
                  padding: const EdgeInsets.only(top: 10),
                  child: Text(l.sessionNote, style: const TextStyle(fontSize: 13, color: AltColors.mute)),
                ),
              ]),
            // Drift.
            SheetSection(title: l.driftTitle, children: [
              SwitchRow(label: l.driftLabel, value: s.drift, onChanged: (v) {
                hub.setDrift(v);
                hub.poke();
              }),
            ]),
            // Places.
            SheetSection(title: env == 'lofi' ? l.lofiChips : l.placesTitle, children: [
              _Grid(children: [
                for (var i = 0; i < presetCount[env]!; i++)
                  ChoiceTile(
                    label: presetName(l, env, i),
                    selected: false,
                    accent: accent,
                    align: Alignment.centerLeft,
                    onTap: () {
                      hub.applyPreset(i);
                      hub.poke();
                    },
                  ),
              ]),
            ]),
            // Zen.
            SheetSection(children: [
              Align(
                alignment: Alignment.centerLeft,
                child: OutlinedButton(
                  style: OutlinedButton.styleFrom(
                    minimumSize: const Size(0, 48),
                    shape: RoundedRectangleBorder(borderRadius: BorderRadius.circular(8)),
                    side: const BorderSide(color: Color(0xFF4A4058)),
                    foregroundColor: AltColors.ink,
                  ),
                  onPressed: () {
                    hub.poke();
                    widget.actions.zen();
                  },
                  child: Text(l.zenButton),
                ),
              ),
              Padding(
                padding: const EdgeInsets.only(top: 10),
                child: Text('${l.zenNote} ${envTap(l, env)}', style: const TextStyle(fontSize: 13, color: AltColors.mute)),
              ),
            ]),
          ],
        );
      },
    );
  }

  void _submitSeed(String v) {
    hub.poke();
    widget.actions.submitSeed(v);
    FocusScope.of(context).unfocus();
  }
}

/// Two equal columns (.chips).
class _Grid extends StatelessWidget {
  const _Grid({required this.children, this.spanLast = false});
  final List<Widget> children;

  /// An odd last child takes the whole row (.envs button:last-child:nth-child(odd)).
  final bool spanLast;

  @override
  Widget build(BuildContext context) {
    final rows = <Widget>[];
    for (var i = 0; i < children.length; i += 2) {
      if (spanLast && i == children.length - 1) {
        rows.add(Padding(padding: EdgeInsets.only(top: i == 0 ? 0 : 6), child: children[i]));
        continue;
      }
      rows.add(Padding(
        padding: EdgeInsets.only(top: i == 0 ? 0 : 6),
        child: IntrinsicHeight(
          child: Row(crossAxisAlignment: CrossAxisAlignment.stretch, children: [
            Expanded(child: children[i]),
            const SizedBox(width: 6),
            Expanded(child: i + 1 < children.length ? children[i + 1] : const SizedBox()),
          ]),
        ),
      ));
    }
    return Column(children: rows);
  }
}
