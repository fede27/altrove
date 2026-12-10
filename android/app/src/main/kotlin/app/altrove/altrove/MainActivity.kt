package app.altrove.altrove

import android.graphics.Rect
import android.os.Build
import io.flutter.embedding.android.FlutterActivity
import io.flutter.embedding.engine.FlutterEngine
import io.flutter.plugin.common.MethodChannel

class MainActivity : FlutterActivity() {
  override fun configureFlutterEngine(flutterEngine: FlutterEngine) {
    super.configureFlutterEngine(flutterEngine)
    // The lo-fi depth rail sits on the right edge: exclude it from the system back gesture
    // (Android allows up to 200 dp per edge; ARCHITECTURE §9.4).
    MethodChannel(flutterEngine.dartExecutor.binaryMessenger, "altrove/system").setMethodCallHandler { call, result ->
      when (call.method) {
        "excludeGestures" -> {
          val rects = (call.arguments as? List<*>).orEmpty().mapNotNull { r ->
            val v = (r as? List<*>)?.map { (it as Number).toInt() } ?: return@mapNotNull null
            if (v.size == 4) Rect(v[0], v[1], v[2], v[3]) else null
          }
          if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.Q) window.decorView.systemGestureExclusionRects = rects
          result.success(null)
        }
        else -> result.notImplemented()
      }
    }
  }
}
