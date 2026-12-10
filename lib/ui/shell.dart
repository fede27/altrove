// The phone screen (ARCHITECTURE §9): the scene edge to edge; above it the status line, the
// oblique card, the toasts, the mini bar and the sheet (or the side panel on wide landscape
// screens), plus the "Entra nel sogno" overlay until the first start (L50).

import 'dart:async';
import 'dart:math' as math;
import 'dart:ui';

import 'package:altrove_engine/altrove_engine.dart';
import 'package:flutter/material.dart';
import 'package:flutter/services.dart';

import '../engine_hub.dart';
import '../gen/ref_tables.g.dart';
import '../l10n/app_localizations.dart';
import '../scenes/scene.dart';
import '../scenes/scene_view.dart';
import 'control_panel.dart';
import 'controls.dart';
import 'depth_rail.dart';
import 'texts.dart';
import 'theme.dart';

class Shell extends StatefulWidget {
  const Shell({super.key, required this.hub, required this.scenes});

  final EngineHub hub;

  /// One scene per environment, in envKeys order.
  final List<Scene> scenes;

  @override
  State<Shell> createState() => _ShellState();
}

class _ShellState extends State<Shell> with TickerProviderStateMixin, WidgetsBindingObserver implements ShellActions {
  static const _hideAfter = Duration(seconds: 6);

  EngineHub get hub => widget.hub;
  int get _env => hub.snap.env.clamp(0, widget.scenes.length - 1);
  Scene get _scene => widget.scenes[_env];
  int _shownEnv = -1;

  // Swipe between environments (§9.4): horizontal drag on the scene.
  double _swipeDx = 0;
  bool _swiping = false;
  List<Rect> _excluded = const [];

  // Interface visibility: 1 shown, 0 hidden (auto-hide after 6 s, or "Non toccarmi").
  late final AnimationController _ui = AnimationController(
      vsync: this, value: 1, duration: const Duration(milliseconds: 250), reverseDuration: const Duration(milliseconds: 1200));
  // Sheet / side panel: 0 closed, 1 open.
  late final AnimationController _sheet = AnimationController(vsync: this, duration: const Duration(milliseconds: 320));
  final ValueNotifier<bool> _lowRate = ValueNotifier(false);

  Timer? _hideTimer;
  bool _hidden = false, _hiddenAtDown = false, _dragging = false;
  bool _everStarted = false;
  bool _seedToast = false;
  double _sheetExtent = 600;

  // Card (15 s, fades in 2.5 s) and toast (2.6 s, fades .6 s), as showCard()/toast() (L886-L887).
  String _cardText = '', _cardSub = '';
  bool _cardOn = false;
  Timer? _cardTimer;
  String _toastText = '';
  bool _toastOn = false;
  Timer? _toastTimer;

  Color _accent = AltColors.rose;
  ThemeData? _theme;

  @override
  void initState() {
    super.initState();
    WidgetsBinding.instance.addObserver(this);
    hub.addEventListener(_onEvent);
    hub.addListener(_onHub);
    _sheet.addListener(() => _lowRate.value = _sheet.value > 0);
    _sheet.addStatusListener((_) => _scheduleHide());
    _accent = _scene.accent(hub.snap);
    _shownEnv = _env;
  }

  @override
  void dispose() {
    WidgetsBinding.instance.removeObserver(this);
    hub.removeEventListener(_onEvent);
    hub.removeListener(_onHub);
    _hideTimer?.cancel();
    _cardTimer?.cancel();
    _toastTimer?.cancel();
    _ui.dispose();
    _sheet.dispose();
    _lowRate.dispose();
    super.dispose();
  }

  @override
  void didChangeAppLifecycleState(AppLifecycleState state) {
    if (state == AppLifecycleState.paused || state == AppLifecycleState.detached) hub.saveNow();
    if (state == AppLifecycleState.resumed) hub.refreshLatency();
  }

  void _onHub() {
    final a = _scene.accent(hub.snap);
    if (a != _accent || _env != _shownEnv) {
      setState(() {
        _accent = a;
        _shownEnv = _env;
      });
    }
    if (!hub.snap.playing && _hidden && !_zen) _show();
  }

  // --- events ----------------------------------------------------------------------------

  void _onEvent(EngineEvent e) {
    if (!mounted) return;
    final l = AppLocalizations.of(context);
    final env = envKeys[e.env.clamp(0, envKeys.length - 1)];
    switch (e.type) {
      case AltEv.card:
        // Shown when heard, like the rest of the world's output.
        final wait = math.max(0.0, e.time - hub.clock.now);
        Timer(Duration(milliseconds: (wait * 1000).round()), () {
          if (mounted) _showCard(cardText(l, env, e.a), cardSub(l, env, e.a, e.b));
        });
      case AltEv.sessionEnd:
        _toast(sessionEndText(l, env));
        _show();
      case AltEv.dream:
        if (_seedToast) {
          _seedToast = false;
          // escName needs the snapshot of the new dream: read it once it is published
          Timer(const Duration(milliseconds: 150), () {
            if (mounted) _toast(l.newDream(env == 'escher' ? escName(l, hub.snap) : modeName(l, env, e.a)));
          });
        }
      case AltEv.preset:
        _toast(presetName(l, env, e.a));
      case AltEv.hold:  // L1211
        _toast(e.a != 0 ? l.descentPausedAt(stationName(l, station(hub.snap.params[0]))) : l.descentResumes);
      case AltEv.flip:  // L1212
        _toast(l.escherFlip);
      case AltEv.ringMute:  // L1213
        _toast(muteText(l, 'mandala', e.a + 1, e.b != 0));
      case AltEv.blow:  // L933
        _toast(l.sandBlows);
      case AltEv.ocean:  // L936
        _toast(l.oceanNotices);
      case AltEv.guest:  // L858: the card of a returning memory, when it is heard
        final wait = math.max(0.0, e.time - hub.clock.now) + .1;
        Timer(Duration(milliseconds: (wait * 1000).round()), () {
          if (!mounted) return;
          final (text, sub) = guestCard(l, hub.snap.guestWord, e.a);
          _showCard(text, sub);
        });
    }
  }

  void _showCard(String text, String sub) {
    setState(() {
      _cardText = text;
      _cardSub = sub;
      _cardOn = true;
    });
    _cardTimer?.cancel();
    _cardTimer = Timer(const Duration(seconds: 15), () {
      if (mounted) setState(() => _cardOn = false);
    });
  }

  void _toast(String m) {
    setState(() {
      _toastText = m;
      _toastOn = true;
    });
    _toastTimer?.cancel();
    _toastTimer = Timer(const Duration(milliseconds: 2600), () {
      if (mounted) setState(() => _toastOn = false);
    });
  }

  // --- visibility --------------------------------------------------------------------------

  bool _zen = false;

  void _show() {
    _zen = false;
    if (_hidden) setState(() => _hidden = false);
    _ui.forward();
    _scheduleHide();
  }

  void _hide() {
    if (!_hidden) setState(() => _hidden = true);
    _ui.reverse();
  }

  void _scheduleHide() {
    _hideTimer?.cancel();
    _hideTimer = Timer(_hideAfter, () {
      if (!mounted) return;
      if (hub.snap.playing && _sheet.value == 0 && !_dragging) _hide();
    });
  }

  void _onPointerDown(PointerDownEvent _) {
    _hiddenAtDown = _hidden;
    if (_hidden) {
      _show();
    } else {
      _scheduleHide();
    }
  }

  // --- ShellActions ------------------------------------------------------------------------

  @override
  void togglePlay() {
    final on = !hub.snap.playing;
    hub.play(on);
    hub.poke();
    if (on) setState(() => _everStarted = true);
    _scheduleHide();
  }

  @override
  void zen() {
    _closeSheet();
    _zen = true;
    _hide();
  }

  @override
  void submitSeed(String seed) {
    _seedToast = true;
    hub.setSeed(seed);
  }

  @override
  void setDragging(bool dragging) {
    _dragging = dragging;
    if (!dragging) _scheduleHide();
  }

  @override
  void switchEnv(int env) {
    if (env < 0 || env >= envKeys.length || env == _env) return;
    HapticFeedback.selectionClick();
    hub.switchEnv(env);
    _scheduleHide();
  }

  // L931: the descent's toast says where it goes or where it stays
  @override
  void setDesc(int minutes) {
    hub.setDesc(minutes);
    final l = AppLocalizations.of(context);
    _toast(minutes != 0 ? l.descentToTide(minutes) : l.descentHeldAt(stationName(l, station(hub.snap.params[0]))));
  }

  // --- swipe between environments ------------------------------------------------------------

  void _swipeStart(DragStartDetails d) {
    final w = MediaQuery.sizeOf(context).width, g = MediaQuery.systemGestureInsetsOf(context);
    // starts inside the system gesture insets belong to the system (back gesture)
    _swiping = d.globalPosition.dx > g.left + 8 && d.globalPosition.dx < w - g.right - 8;
    _swipeDx = 0;
  }

  void _swipeUpdate(DragUpdateDetails d) {
    if (!_swiping) return;
    setState(() => _swipeDx += d.primaryDelta ?? 0);
  }

  void _swipeEnd(DragEndDetails d) {
    if (!_swiping) return;
    final w = MediaQuery.sizeOf(context).width, v = d.primaryVelocity ?? 0;
    final go = _swipeDx.abs() > w * .22 || v.abs() > 700;
    final dir = (_swipeDx.abs() > 1 ? _swipeDx : v) < 0 ? 1 : -1;
    _swiping = false;
    setState(() => _swipeDx = 0);
    hub.poke();
    if (go) switchEnv(_env + dir);
  }

  void _openSheet() {
    HapticFeedback.selectionClick();
    _sheet.animateTo(1, curve: Curves.easeOutCubic);
  }

  void _closeSheet() {
    FocusManager.instance.primaryFocus?.unfocus();
    _sheet.animateTo(0, curve: Curves.easeInCubic);
  }

  void _dragSheet(DragUpdateDetails d, {bool horizontal = false}) {
    final delta = horizontal ? d.primaryDelta! : -d.primaryDelta!;
    _sheet.value = (_sheet.value + (horizontal ? -delta : delta) / _sheetExtent).clamp(0.0, 1.0);
  }

  void _endSheetDrag(DragEndDetails d, {bool horizontal = false}) {
    final v = horizontal ? d.primaryVelocity! : -d.primaryVelocity!;
    final open = horizontal ? v < -300 || (v.abs() < 300 && _sheet.value > .4) : v > 300 || (v.abs() < 300 && _sheet.value > .4);
    open ? _openSheet() : _closeSheet();
  }

  // --- scene taps (L1208-L1218) ------------------------------------------------------------

  void _onTapScene(Offset p) {
    hub.poke();
    if (_hiddenAtDown) return;  // a tap with the interface hidden only brings it back
    final s = hub.snap;
    switch (_scene.hitTest(p)) {
      case TapVoice(:final index) when index < s.orbs.length:
        final nowMuted = !s.orbs[index].muted;
        hub.muteVoice(index);
        HapticFeedback.selectionClick();
        _toast(muteText(AppLocalizations.of(context), hub.envKey, index + 1, nowMuted));
      case TapRing(:final index):
        HapticFeedback.selectionClick();
        hub.muteRing(index);
      case TapFlip():
        HapticFeedback.selectionClick();
        hub.escherFlip();
      case TapHold():
        HapticFeedback.selectionClick();
        hub.lofiHold();
      default:
        break;
    }
  }

  // --- build -------------------------------------------------------------------------------

  @override
  Widget build(BuildContext context) {
    final theme = _theme = (_theme != null && _theme!.colorScheme.primary == _accent) ? _theme! : altroveTheme(_accent);
    final mq = MediaQuery.of(context);
    final size = mq.size, pad = mq.padding;
    final side = size.width >= 600 && size.width > size.height;
    _sheetExtent = side ? 380 : math.min(size.height * .86, size.height - pad.top - 24);
    final light = _scene.isLight;
    final lofi = hub.envKey == 'lofi';
    _updateExclusion(lofi && !_hidden, size, pad);

    return AnnotatedRegion<SystemUiOverlayStyle>(
      value: (light ? SystemUiOverlayStyle.dark : SystemUiOverlayStyle.light).copyWith(
        statusBarColor: Colors.transparent,
        systemNavigationBarColor: Colors.transparent,
        systemNavigationBarDividerColor: Colors.transparent,
        systemNavigationBarContrastEnforced: false,
      ),
      child: Theme(
        data: theme,
        child: PopScope(
          canPop: false,
          onPopInvokedWithResult: (didPop, _) {
            if (didPop) return;
            if (_sheet.value > 0) {
              _closeSheet();
            } else {
              SystemNavigator.pop();
            }
          },
          child: Scaffold(
            backgroundColor: AltColors.bg,
            resizeToAvoidBottomInset: false,
            body: Listener(
              onPointerDown: _onPointerDown,
              behavior: HitTestBehavior.translucent,
              child: Stack(fit: StackFit.expand, children: [
                Positioned.fill(
                  child: GestureDetector(
                    onHorizontalDragStart: _swipeStart,
                    onHorizontalDragUpdate: _swipeUpdate,
                    onHorizontalDragEnd: _swipeEnd,
                    child: SceneView(hub: hub, scene: _scene, env: _env, onTapScene: _onTapScene, lowRate: _lowRate),
                  ),
                ),
                if (_swipeDx != 0) _swipeHint(size),
                _statusLine(pad, light),
                if (lofi) _depthRail(size, pad),
                if (!_everStarted && !hub.snap.playing) _startOverlay(),
                Positioned(
                  left: 0,
                  right: side ? null : 0,
                  bottom: 0,
                  width: side ? math.min(560, size.width - 32) : null,
                  child: _bottomBand(pad, side),
                ),
                ..._sheetLayers(size, pad, side),
                _toastLayer(pad),
              ]),
            ),
          ),
        ),
      ),
    );
  }

  Widget _statusLine(EdgeInsets pad, bool light) {
    final color = light ? const Color(0xFF2B2723) : const Color(0xFFF4F1F8);
    final shadow = [Shadow(color: light ? const Color(0x99FFFFFF) : const Color(0x8C000000), blurRadius: light ? 6 : 8, offset: const Offset(0, 1))];
    final style = TextStyle(fontFamily: condensed, fontSize: 15, fontWeight: FontWeight.w500, height: 1.3, color: color, shadows: shadow);
    return Positioned(
      left: 18 + pad.left,
      right: 18 + pad.right,
      top: pad.top + 10,
      child: IgnorePointer(
        child: AnimatedBuilder(
          animation: _ui,
          builder: (context, child) => Opacity(opacity: .35 + .65 * _ui.value, child: child),
          child: ListenableBuilder(
            listenable: hub,
            builder: (context, _) {
              final l = AppLocalizations.of(context);
              return Row(
                mainAxisAlignment: MainAxisAlignment.spaceBetween,
                children: [
                  Flexible(child: Text(statusMode(l, hub), style: style, overflow: TextOverflow.ellipsis)),
                  const SizedBox(width: 12),
                  Text(statusTime(l, hub, everStarted: _everStarted), style: style),
                ],
              );
            },
          ),
        ),
      ),
    );
  }

  Widget _startOverlay() {
    final l = AppLocalizations.of(context);
    return Center(
      child: ClipRRect(
        borderRadius: BorderRadius.circular(999),
        child: BackdropFilter(
          filter: ImageFilter.blur(sigmaX: 6, sigmaY: 6),
          child: Material(
            color: const Color(0x730D0A14),
            shape: const StadiumBorder(side: BorderSide(color: Color(0x80FFFFFF))),
            child: InkWell(
              customBorder: const StadiumBorder(),
              onTap: () {
                HapticFeedback.lightImpact();
                if (!hub.snap.playing) togglePlay();
              },
              child: Padding(
                padding: const EdgeInsets.symmetric(horizontal: 30, vertical: 15),
                child: Text(l.enterDream, style: titleStyle(22, color: Colors.white)),
              ),
            ),
          ),
        ),
      ),
    );
  }

  /// Card above the mini bar; the mini bar folds away when the interface hides.
  Widget _bottomBand(EdgeInsets pad, bool side) {
    return Column(
      mainAxisSize: MainAxisSize.min,
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        _cardLayer(),
        SizeTransition(
          sizeFactor: CurvedAnimation(parent: _ui, curve: Curves.easeInOut),
          alignment: Alignment.topCenter,
          child: FadeTransition(
            opacity: _ui,
            child: IgnorePointer(
              ignoring: _hidden,
              child: Column(mainAxisSize: MainAxisSize.min, crossAxisAlignment: CrossAxisAlignment.stretch, children: [
                _dots(),
                _miniBar(pad, side),
              ]),
            ),
          ),
        ),
        SizedBox(height: pad.bottom),
      ],
    );
  }

  /// The environments as dots just above the mini bar (§9.2): the current one in the accent.
  Widget _dots() {
    final l = AppLocalizations.of(context);
    return Row(
      mainAxisAlignment: MainAxisAlignment.center,
      children: [
        for (var i = 0; i < envKeys.length; i++)
          Semantics(
            button: true,
            selected: i == _env,
            label: envName(l, envKeys[i]),
            child: InkResponse(
              onTap: () {
                hub.poke();
                switchEnv(i);
              },
              radius: 18,
              child: SizedBox(
                width: 32,
                height: 32,
                child: Center(
                  child: AnimatedContainer(
                    duration: const Duration(milliseconds: 250),
                    width: i == _env ? 9 : 6,
                    height: i == _env ? 9 : 6,
                    decoration: BoxDecoration(
                      shape: BoxShape.circle,
                      color: i == _env ? _accent : Colors.white.withValues(alpha: .45),
                      boxShadow: const [BoxShadow(color: Color(0x66000000), blurRadius: 4)],
                    ),
                  ),
                ),
              ),
            ),
          ),
      ],
    );
  }

  /// While swiping, the next environment's name slides in from the side it comes from.
  Widget _swipeHint(Size size) {
    final l = AppLocalizations.of(context);
    final target = _env + (_swipeDx < 0 ? 1 : -1);
    if (target < 0 || target >= envKeys.length) return const SizedBox.shrink();
    final k = (_swipeDx.abs() / (size.width * .22)).clamp(0.0, 1.0);
    return Positioned.fill(
      child: IgnorePointer(
        child: ColoredBox(
          color: Color.fromRGBO(5, 4, 10, .35 * k),
          child: Align(
            alignment: Alignment(_swipeDx < 0 ? .7 - .4 * k : -.7 + .4 * k, -.1),
            child: Opacity(opacity: k, child: Text(envName(l, envKeys[target]), style: titleStyle(30, color: Colors.white))),
          ),
        ),
      ),
    );
  }

  Rect _railRect(Size size, EdgeInsets pad) {
    final g = MediaQuery.systemGestureInsetsOf(context);
    final h = math.min(200.0, size.height * .34);  // Android excludes at most 200 dp per edge
    final right = math.max(g.right, pad.right) + 2;
    return Rect.fromLTWH(size.width - right - 48, size.height * .42 - h / 2, 48, h);
  }

  Widget _depthRail(Size size, EdgeInsets pad) {
    final l = AppLocalizations.of(context);
    final r = _railRect(size, pad);
    return Positioned.fromRect(
      rect: r,
      child: FadeTransition(
        opacity: _ui,
        child: IgnorePointer(
          ignoring: _hidden,
          child: ListenableBuilder(
            listenable: hub,
            builder: (context, _) => DepthRail(
              value: hub.param('axis'),
              accent: _accent,
              label: envAxis(l, 'lofi'),
              onDragging: setDragging,
              onChanged: (v) {
                hub.setParam('axis', v);
                hub.poke();
              },
            ),
          ),
        ),
      ),
    );
  }

  void _updateExclusion(bool on, Size size, EdgeInsets pad) {
    final rects = on ? [_railRect(size, pad)] : const <Rect>[];
    if (rects.length == _excluded.length && (rects.isEmpty || rects.first == _excluded.first)) return;
    _excluded = rects;
    WidgetsBinding.instance.addPostFrameCallback((_) {
      if (mounted) excludeSystemGestures(context, rects);
    });
  }

  Widget _cardLayer() {
    return IgnorePointer(
      child: Align(
        alignment: Alignment.centerLeft,
        child: AnimatedOpacity(
          opacity: _cardOn ? 1 : 0,
          duration: const Duration(milliseconds: 2500),
          child: Container(
            margin: const EdgeInsets.fromLTRB(18, 0, 18, 12),
            constraints: const BoxConstraints(maxWidth: 380),
            child: ClipRect(
              child: BackdropFilter(
                filter: ImageFilter.blur(sigmaX: 6, sigmaY: 6),
                child: Container(
                  padding: const EdgeInsets.fromLTRB(16, 14, 16, 14),
                  decoration: BoxDecoration(
                    color: const Color(0x8C0D0A14),
                    border: Border(left: BorderSide(color: _accent, width: 2)),
                  ),
                  child: Semantics(
                    liveRegion: true,
                    child: Column(
                      crossAxisAlignment: CrossAxisAlignment.start,
                      mainAxisSize: MainAxisSize.min,
                      children: [
                        Text(_cardText, style: titleStyle(22, weight: FontWeight.w300)),
                        const SizedBox(height: 6),
                        Text(_cardSub, style: const TextStyle(fontSize: 13, color: AltColors.mute)),
                      ],
                    ),
                  ),
                ),
              ),
            ),
          ),
        ),
      ),
    );
  }

  Widget _toastLayer(EdgeInsets pad) {
    return Positioned(
      left: 18,
      right: 18,
      top: pad.top + 40,
      child: IgnorePointer(
        child: Center(
          child: AnimatedOpacity(
            opacity: _toastOn ? 1 : 0,
            duration: const Duration(milliseconds: 600),
            child: Semantics(
              liveRegion: true,
              child: Container(
                padding: const EdgeInsets.symmetric(horizontal: 14, vertical: 9),
                decoration: BoxDecoration(color: const Color(0xB30D0A14), borderRadius: BorderRadius.circular(8)),
                child: Text(_toastText, textAlign: TextAlign.center, style: const TextStyle(fontSize: 14, color: AltColors.ink)),
              ),
            ),
          ),
        ),
      ),
    );
  }

  Widget _miniBar(EdgeInsets pad, bool side) {
    final l = AppLocalizations.of(context);
    return GestureDetector(
      onVerticalDragStart: (_) => _dragging = true,
      onVerticalDragUpdate: _dragSheet,
      onVerticalDragEnd: (d) {
        _dragging = false;
        _endSheetDrag(d);
      },
      child: Container(
        margin: EdgeInsets.fromLTRB(12 + pad.left, 0, 12 + pad.right, 12),
        child: ClipRRect(
          borderRadius: BorderRadius.circular(24),
          child: BackdropFilter(
            filter: ImageFilter.blur(sigmaX: 18, sigmaY: 18),
            child: Container(
              decoration: BoxDecoration(
                color: AltColors.panel.withValues(alpha: .62),
                border: Border.all(color: Colors.white.withValues(alpha: .07)),
                borderRadius: BorderRadius.circular(24),
              ),
              padding: const EdgeInsets.fromLTRB(14, 6, 6, 10),
              child: ListenableBuilder(
                listenable: hub,
                builder: (context, _) {
                  final s = hub.snap, env = hub.envKey, ends = envEnds(l, env);
                  return Column(
                    mainAxisSize: MainAxisSize.min,
                    crossAxisAlignment: CrossAxisAlignment.stretch,
                    children: [
                      Center(
                        child: Container(
                          width: 36,
                          height: 4,
                          margin: const EdgeInsets.only(bottom: 8, right: 8),
                          decoration: BoxDecoration(color: AltColors.mute.withValues(alpha: .5), borderRadius: BorderRadius.circular(2)),
                        ),
                      ),
                      Row(children: [
                        PlayButton(playing: s.playing, onPressed: togglePlay, accent: _accent, label: null),
                        const SizedBox(width: 14),
                        Expanded(
                          child: Column(
                            crossAxisAlignment: CrossAxisAlignment.start,
                            children: [
                              Text(envName(l, env), style: titleStyle(24), maxLines: 1, overflow: TextOverflow.ellipsis),
                              // lo-fi: the descent's chip ("Marea tra 21:30", L809) under the name
                              Text(env == 'lofi' && s.playing ? statusTime(l, hub, everStarted: true) : envAxis(l, env),
                                  style: TextStyle(fontSize: 13, color: env == 'lofi' && s.playing ? _accent : AltColors.mute), maxLines: 1),
                            ],
                          ),
                        ),
                        IconButton(
                          tooltip: l.moreControls,
                          onPressed: _openSheet,
                          iconSize: 26,
                          constraints: const BoxConstraints(minWidth: 48, minHeight: 48),
                          icon: const Icon(Icons.tune_rounded, color: AltColors.ink),
                        ),
                      ]),
                      Padding(
                        padding: const EdgeInsets.only(right: 8, top: 4),
                        child: EngineSlider(
                          value: hub.param('axis'),
                          gradient: [AltColors.pearl, _accent],
                          ticks: env == 'lofi' ? stationEdges : null,
                          semanticLabel: envAxis(l, env),
                          onDragging: setDragging,
                          onChanged: (v) {
                            hub.setParam('axis', v);
                            hub.poke();
                          },
                        ),
                      ),
                      Padding(padding: const EdgeInsets.only(right: 8), child: EndsRow(ends.$1, ends.$2)),
                    ],
                  );
                },
              ),
            ),
          ),
        ),
      ),
    );
  }

  List<Widget> _sheetLayers(Size size, EdgeInsets pad, bool side) {
    final kb = MediaQuery.viewInsetsOf(context).bottom;
    final barrier = AnimatedBuilder(
      animation: _sheet,
      builder: (context, _) => _sheet.value == 0
          ? const SizedBox.shrink()
          : Positioned.fill(
              child: GestureDetector(
                onTap: _closeSheet,
                child: ColoredBox(color: Colors.black.withValues(alpha: .28 * _sheet.value)),
              ),
            ),
    );
    final panel = ClipRRect(
      borderRadius: side ? const BorderRadius.horizontal(left: Radius.circular(28)) : const BorderRadius.vertical(top: Radius.circular(28)),
      child: BackdropFilter(
        filter: ImageFilter.blur(sigmaX: 24, sigmaY: 24),
        child: Container(
          color: AltColors.panel.withValues(alpha: .80),
          child: Column(children: [
            GestureDetector(
              behavior: HitTestBehavior.opaque,
              onVerticalDragUpdate: side ? null : _dragSheet,
              onVerticalDragEnd: side ? null : _endSheetDrag,
              onHorizontalDragUpdate: side ? (d) => _dragSheet(d, horizontal: true) : null,
              onHorizontalDragEnd: side ? (d) => _endSheetDrag(d, horizontal: true) : null,
              child: SizedBox(
                height: 28 + (side ? pad.top : 0),
                width: double.infinity,
                child: Align(
                  alignment: Alignment.bottomCenter,
                  child: Container(
                    width: 36,
                    height: 4,
                    margin: const EdgeInsets.only(bottom: 10),
                    decoration: BoxDecoration(color: AltColors.mute.withValues(alpha: .5), borderRadius: BorderRadius.circular(2)),
                  ),
                ),
              ),
            ),
            Expanded(
              child: MediaQuery.removePadding(
                context: context,
                removeTop: true,
                child: Padding(
                  padding: EdgeInsets.only(bottom: side ? pad.bottom : (kb > 0 ? 0 : pad.bottom)),
                  child: ControlPanel(hub: hub, actions: this, accent: _accent),
                ),
              ),
            ),
          ]),
        ),
      ),
    );
    final sheet = AnimatedBuilder(
      animation: _sheet,
      builder: (context, child) {
        if (_sheet.value == 0) return const SizedBox.shrink();
        if (side) {
          return Positioned(
            top: 0,
            bottom: 0,
            right: 0,
            width: _sheetExtent,
            child: Transform.translate(offset: Offset((1 - _sheet.value) * _sheetExtent, 0), child: child),
          );
        }
        final h = math.min(_sheetExtent, size.height - kb - pad.top - 24);
        return Positioned(
          left: 0,
          right: 0,
          bottom: kb,
          height: h,
          child: Transform.translate(offset: Offset(0, (1 - _sheet.value) * (h + kb)), child: child),
        );
      },
      child: panel,
    );
    return [barrier, sheet];
  }
}
