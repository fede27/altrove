// Shared controls: sliders that follow the finger while the engine catches up, the axis slider
// with its pearl-to-accent track (#axis, L68-L70) and the label rows (.lab, L76-L77).

import 'package:flutter/material.dart';
import 'package:flutter/services.dart';

import 'theme.dart';

/// A 0..1 slider fed by the engine's snapshot. While dragging it shows the finger's value, so the
/// one-frame lag of the snapshot never makes the thumb jump back.
class EngineSlider extends StatefulWidget {
  const EngineSlider({super.key, required this.value, required this.onChanged, this.gradient, this.ticks, this.semanticLabel, this.onDragging});

  final double value;
  final ValueChanged<double> onChanged;
  final List<Color>? gradient;

  /// Marks on the track (the lo-fi stations); crossing one gives a light haptic tick.
  final List<double>? ticks;
  final String? semanticLabel;
  final ValueChanged<bool>? onDragging;

  @override
  State<EngineSlider> createState() => _EngineSliderState();
}

class _EngineSliderState extends State<EngineSlider> {
  double? _drag;

  @override
  Widget build(BuildContext context) {
    final slider = Slider(
      value: (_drag ?? widget.value).clamp(0.0, 1.0),
      semanticFormatterCallback: (v) => '${(v * 100).round()}%',
      onChangeStart: (v) {
        widget.onDragging?.call(true);
        setState(() => _drag = v);
      },
      onChanged: (v) {
        final before = _drag ?? widget.value;
        if (widget.ticks != null && widget.ticks!.any((t) => (before < t) != (v < t))) HapticFeedback.selectionClick();
        setState(() => _drag = v);
        widget.onChanged((v * 100).roundToDouble() / 100);  // step 0.01, as the web inputs
      },
      onChangeEnd: (v) {
        widget.onDragging?.call(false);
        setState(() => _drag = null);
      },
    );
    final themed = widget.gradient == null
        ? slider
        : SliderTheme(data: SliderTheme.of(context).copyWith(trackShape: GradientTrackShape(widget.gradient!, ticks: widget.ticks ?? const [])), child: slider);
    return Semantics(label: widget.semanticLabel, child: themed);
  }
}

/// A track painted as one gradient, like the web's #axis (no "progress" part).
class GradientTrackShape extends SliderTrackShape with BaseSliderTrackShape {
  const GradientTrackShape(this.colors, {this.ticks = const []});
  final List<Color> colors;
  final List<double> ticks;

  @override
  void paint(PaintingContext context, Offset offset,
      {required RenderBox parentBox,
      required SliderThemeData sliderTheme,
      required Animation<double> enableAnimation,
      required Offset thumbCenter,
      Offset? secondaryOffset,
      bool isEnabled = false,
      bool isDiscrete = false,
      required TextDirection textDirection}) {
    final rect = getPreferredRect(parentBox: parentBox, offset: offset, sliderTheme: sliderTheme);
    final paint = Paint()..shader = LinearGradient(colors: colors).createShader(rect);
    context.canvas.drawRRect(RRect.fromRectAndRadius(rect, Radius.circular(rect.height / 2)), paint);
    final tick = Paint()
      ..color = AltColors.ink.withValues(alpha: .55)
      ..strokeWidth = 1.5;
    for (final t in ticks) {
      final x = rect.left + t * rect.width;
      context.canvas.drawLine(Offset(x, rect.center.dy - 6), Offset(x, rect.center.dy + 6), tick);
    }
  }
}

/// "Name   description" above a slider (.lab).
class LabelRow extends StatelessWidget {
  const LabelRow(this.name, [this.desc, Key? key]) : super(key: key);
  final String name;
  final String? desc;

  @override
  Widget build(BuildContext context) => Padding(
        padding: const EdgeInsets.only(top: 6),
        child: Row(
          crossAxisAlignment: CrossAxisAlignment.baseline,
          textBaseline: TextBaseline.alphabetic,
          children: [
            Text(name, style: const TextStyle(fontSize: 15)),
            const SizedBox(width: 10),
            if (desc != null)
              Expanded(
                child: Text(desc!, textAlign: TextAlign.right, style: const TextStyle(fontSize: 13, color: AltColors.mute)),
              ),
          ],
        ),
      );
}

/// The two ends of the axis (.ends).
class EndsRow extends StatelessWidget {
  const EndsRow(this.a, this.b, {super.key});
  final String a, b;

  @override
  Widget build(BuildContext context) => Padding(
        padding: const EdgeInsets.symmetric(horizontal: 4),
        child: Row(
          mainAxisAlignment: MainAxisAlignment.spaceBetween,
          children: [
            Text(a, style: const TextStyle(fontSize: 14, color: AltColors.mute)),
            Text(b, style: const TextStyle(fontSize: 14, color: AltColors.mute)),
          ],
        ),
      );
}

/// A section of the sheet: a pearl title (h2) above its content, with the top rule.
class SheetSection extends StatelessWidget {
  const SheetSection({super.key, this.title, required this.children});
  final String? title;
  final List<Widget> children;

  @override
  Widget build(BuildContext context) => Container(
        padding: const EdgeInsets.symmetric(vertical: 14),
        decoration: const BoxDecoration(border: Border(top: BorderSide(color: AltColors.line))),
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: [
            if (title != null) Padding(padding: const EdgeInsets.only(bottom: 6), child: Text(title!, style: titleStyle(19, color: AltColors.pearl))),
            ...children,
          ],
        ),
      );
}

/// The round play/pause button (.big), with a light haptic tick.
class PlayButton extends StatelessWidget {
  const PlayButton({super.key, required this.playing, required this.onPressed, required this.accent, this.size = 56, this.label});
  final bool playing;
  final VoidCallback onPressed;
  final Color accent;
  final double size;
  final String? label;

  @override
  Widget build(BuildContext context) {
    final bg = playing ? accent : AltColors.ink;
    return Semantics(
      button: true,
      toggled: playing,
      label: label,
      child: Material(
        color: bg,
        shape: label == null ? const CircleBorder() : const StadiumBorder(),
        child: InkWell(
          customBorder: label == null ? const CircleBorder() : const StadiumBorder(),
          onTap: () {
            HapticFeedback.lightImpact();
            onPressed();
          },
          child: SizedBox(
            height: size,
            width: label == null ? size : null,
            child: Padding(
              padding: EdgeInsets.symmetric(horizontal: label == null ? 0 : 22),
              child: Row(
                mainAxisSize: MainAxisSize.min,
                mainAxisAlignment: MainAxisAlignment.center,
                children: [
                  Icon(playing ? Icons.pause_rounded : Icons.play_arrow_rounded, color: AltColors.panel, size: size * .5),
                  if (label != null) ...[
                    const SizedBox(width: 6),
                    Text(label!, style: titleStyle(20, color: AltColors.panel)),
                  ],
                ],
              ),
            ),
          ),
        ),
      ),
    );
  }
}

/// A row of equal segments (.seg), the selected one outlined in the accent.
class Segments<T> extends StatelessWidget {
  const Segments({super.key, required this.values, required this.labels, required this.selected, required this.onSelect, required this.accent});
  final List<T> values;
  final List<String> labels;
  final T selected;
  final ValueChanged<T> onSelect;
  final Color accent;

  @override
  Widget build(BuildContext context) => Row(
        children: [
          for (var i = 0; i < values.length; i++) ...[
            if (i > 0) const SizedBox(width: 6),
            Expanded(child: ChoiceTile(label: labels[i], selected: values[i] == selected, accent: accent, onTap: () => onSelect(values[i]))),
          ],
        ],
      );
}

class ChoiceTile extends StatelessWidget {
  const ChoiceTile({super.key, required this.label, required this.selected, required this.accent, required this.onTap, this.align = Alignment.center});
  final String label;
  final bool selected;
  final Color accent;
  final VoidCallback onTap;
  final Alignment align;

  @override
  Widget build(BuildContext context) => Semantics(
        button: true,
        selected: selected,
        child: Material(
          color: selected ? accent.withValues(alpha: .14) : AltColors.field,
          shape: RoundedRectangleBorder(
            borderRadius: BorderRadius.circular(8),
            side: BorderSide(color: selected ? accent : AltColors.line),
          ),
          child: InkWell(
            borderRadius: BorderRadius.circular(8),
            onTap: onTap,
            child: Container(
              constraints: const BoxConstraints(minHeight: 48),
              alignment: align,
              padding: const EdgeInsets.symmetric(horizontal: 10, vertical: 6),
              child: Text(label, style: const TextStyle(fontSize: 15, height: 1.2)),
            ),
          ),
        ),
      );
}

/// A switch with its label (.sw), the whole row tappable.
class SwitchRow extends StatelessWidget {
  const SwitchRow({super.key, required this.label, required this.value, required this.onChanged});
  final String label;
  final bool value;
  final ValueChanged<bool> onChanged;

  @override
  Widget build(BuildContext context) => MergeSemantics(
        child: InkWell(
          onTap: () => onChanged(!value),
          child: ConstrainedBox(
            constraints: const BoxConstraints(minHeight: 48),
            child: Row(
              children: [
                Switch(value: value, onChanged: onChanged),
                const SizedBox(width: 12),
                Expanded(child: Text(label, style: const TextStyle(fontSize: 15))),
              ],
            ),
          ),
        ),
      );
}
