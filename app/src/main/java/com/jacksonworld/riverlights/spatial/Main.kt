package com.jacksonworld.riverlights.spatial

import android.util.Log
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.unit.dp
import com.jacksonworld.riverlights.spatial.platform.LaunchActivity
import com.jacksonworld.riverlights.spatial.platform.SpatialApplication
import com.pico.spatial.ui.design.*
import com.pico.spatial.ui.foundation.dsl.DefaultWindowContainer
import com.pico.spatial.ui.foundation.dsl.SpatialAppScope

// Fixed palette shared with the gold wing artwork and valley scene previews.
private object Valley {
    val fillPrimary = Color(0xFF092830) // design-style: fixed-figma-color Valley.fillPrimary
    val fillSecondary = Color(0xFF19434A) // design-style: fixed-figma-color Valley.fillSecondary
    val fillTertiary = Color(0xFFFFD788) // design-style: fixed-figma-color Valley.fillTertiary
    val labelPrimary = Color(0xFFFFF9E9) // design-style: fixed-figma-color Valley.labelPrimary
    val labelPrimaryLight = Color(0xFF093238) // design-style: fixed-figma-color Valley.labelPrimaryLight
    val labelSecondary = Color(0xFFBDDBD9) // design-style: fixed-figma-color Valley.labelSecondary
    val error = Color(0xFFFFB6A6) // design-style: fixed-figma-color Valley.error
    val alert = Color(0xFFFFDC9B) // design-style: fixed-figma-color Valley.alert
    val passable = Color(0xFF80E4BF) // design-style: fixed-figma-color Valley.passable
    val interaction = Color(0xFF93E3CD) // design-style: fixed-figma-color Valley.interaction
    val dividerLine = Color(0xFF386069) // design-style: fixed-figma-color Valley.dividerLine
}

private val views = intArrayOf(
    R.drawable.zone1, R.drawable.zone2, R.drawable.zone3, R.drawable.zone4, R.drawable.zone5,
    R.drawable.zone6, R.drawable.zone7, R.drawable.zone8, R.drawable.zone9, R.drawable.zone10,
    R.drawable.zone11, R.drawable.zone12, R.drawable.zone13, R.drawable.zone14, R.drawable.zone15,
    R.drawable.zone16, R.drawable.zone17, R.drawable.zone18, R.drawable.zone19, R.drawable.zone20
)

fun mainApp(scope: SpatialAppScope) = with(scope) {
    DefaultWindowContainer {
        val context = LocalContext.current
        val scheme = remember(context) {
            val system = systemColorScheme(context)
            system.copy(
                fillPrimary = Valley.fillPrimary, fillSecondary = Valley.fillSecondary,
                fillTertiary = Valley.fillTertiary, fillLight = system.fillLight,
                labelPrimary = Valley.labelPrimary, labelPrimaryLight = Valley.labelPrimaryLight,
                labelSecondary = Valley.labelSecondary, labelTertiary = system.labelTertiary,
                labelQuaternary = system.labelQuaternary, lightenHover = system.lightenHover,
                lightenPressed = system.lightenPressed, error = Valley.error,
                alert = Valley.alert, passable = Valley.passable,
                interaction = Valley.interaction, dividerLine = Valley.dividerLine
            )
        }
        PicoTheme(colorScheme = scheme) {
            val host = (context.applicationContext as SpatialApplication).host
            val book = host?.book
            if (host != null && book != null) Atlas(host, book)
        }
    }
}

@Composable
private fun Atlas(host: LaunchActivity, book: Journal) {
    val c = PicoTheme.colorScheme
    val type = PicoTheme.typography
    val index = host.selected
    val place = book.places[index]
    LaunchedEffect(index, host.help) {
        Log.i("RiverSpatial", "WINDOW region=$index name=${place.name} help=${host.help}")
    }
    // design-style: opaque-root
    Row(Modifier.fillMaxSize().background(c.fillPrimary)) {
        Column(Modifier.fillMaxHeight().weight(.40f)) {
            Box(Modifier.fillMaxWidth().weight(1f)) {
                Image(painterResource(views[index]), place.name, Modifier.fillMaxSize(),
                    contentScale = ContentScale.Crop)
                Box(Modifier.fillMaxSize().background(Brush.verticalGradient(
                    0f to c.fillPrimary.copy(alpha = .68f), .33f to Color.Transparent,
                    .78f to Color.Transparent, 1f to c.fillPrimary)))
                Row(Modifier.padding(26.dp), verticalAlignment = Alignment.CenterVertically) {
                    Image(painterResource(R.drawable.riverlights), null,
                        Modifier.size(48.dp).clip(RoundedCornerShape(12.dp)))
                    Spacer(Modifier.width(12.dp))
                    Text("林克", style = type.headlineMedium, color = c.labelPrimary)
                }
            }
            Column(Modifier.padding(start = 32.dp, end = 24.dp, bottom = 32.dp)) {
                Text(if (book.restored && book.current == index) "上次停留" else "目的地  ·  %02d".format(index + 1),
                    color = c.interaction, style = type.labelLarge)
                Spacer(Modifier.height(6.dp))
                Text(place.name, color = c.labelPrimary, style = type.displaySmall)
                Spacer(Modifier.height(8.dp))
                Text("野外任务  ${place.jobs}/5    ·    ${place.hall}  ${if (place.sealed) "已通关" else ""}",
                    style = type.bodyMedium, color = c.labelSecondary)
                Spacer(Modifier.height(22.dp))
                val label = when {
                    host.departing -> "正在进入…"
                    host.failed -> "重新进入"
                    book.restored && book.current == index -> "继续冒险"
                    else -> "进入旷野"
                }
                Action(label, Modifier.fillMaxWidth(), primary = true, enabled = !host.departing) { host.enter() }
            }
        }
        Column(Modifier.weight(.60f).fillMaxHeight().padding(28.dp, 32.dp, 32.dp, 32.dp)) {
            Row(Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically) {
                Text(if (host.help) "手柄操作" else "远行图", style = type.headlineLarge, color = c.labelPrimary)
                Spacer(Modifier.weight(1f))
                Action(if (host.help) "返回地图" else "操作说明", Modifier.width(142.dp)) { host.help = !host.help }
            }
            Spacer(Modifier.height(12.dp))
            Text("野外任务  ${book.jobs} / 100        圣印  ${book.seals} / 20",
                style = type.titleSmall, color = c.interaction)
            Spacer(Modifier.height(16.dp))
            if (host.help) Controls(Modifier.weight(1f))
            else Column(Modifier.weight(1f), verticalArrangement = Arrangement.SpaceEvenly) {
                repeat(4) { row ->
                    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                        repeat(5) { column ->
                            val i = row * 5 + column
                            Action(book.places[i].name, Modifier.weight(1f), selected = i == index,
                                complete = book.places[i].sealed) { host.select(i) }
                        }
                    }
                }
            }
            Spacer(Modifier.height(18.dp))
            Box(Modifier.height(1.dp).fillMaxWidth().background(c.dividerLine))
            Spacer(Modifier.height(18.dp))
            Text(if (host.failed) "未能进入沉浸模式" else place.task, style = type.titleMedium,
                color = if (host.failed) c.error else c.fillTertiary)
            Spacer(Modifier.height(6.dp))
            Text(if (host.failed) "请检查头显状态后重试" else place.hint, style = type.bodyLarge, color = c.labelSecondary)
        }
    }
}

@Composable
private fun Controls(modifier: Modifier) {
    val c = PicoTheme.colorScheme
    val rows = listOf(
        "移动" to "左摇杆移动，按住 B 冲刺",
        "视角" to "右摇杆转向，下拨回头，按下回正",
        "跳跃" to "捏左握把跳跃，下落时再捏一次开伞",
        "攀爬" to "面向岩壁向前推左摇杆，按住左扳机",
        "交互" to "按 A 互动，按 X 切换法器，右扳机施法",
        "地图" to "短按 Y 打开，左摇杆选区，按 A 传送",
        "返回" to "同时按住 X 和 Y 两秒，回到空间窗口"
    )
    Column(modifier.fillMaxWidth(), verticalArrangement = Arrangement.SpaceEvenly) {
        for ((key, description) in rows) Row(verticalAlignment = Alignment.CenterVertically) {
            Text(key, Modifier.width(82.dp), color = c.fillTertiary, style = PicoTheme.typography.labelLarge)
            Text(description, color = c.labelPrimary, style = PicoTheme.typography.bodyMedium)
        }
    }
}

@Composable
private fun Action(label: String, modifier: Modifier, selected: Boolean = false, primary: Boolean = false,
                   complete: Boolean = false, enabled: Boolean = true, onClick: () -> Unit) {
    val c = PicoTheme.colorScheme
    val shape = RoundedCornerShape(if (primary) 32.dp else 18.dp)
    val fill = when {
        primary -> c.fillTertiary
        selected -> c.interaction
        else -> c.fillSecondary
    }
    val ink = if (primary || selected) c.labelPrimaryLight else if (complete) c.passable else c.labelPrimary
    Button(onClick = onClick, enabled = enabled, shape = shape,
        modifier = modifier.clip(shape).border(1.dp, if (primary || selected) fill else c.dividerLine, shape),
        size = ButtonDefaults.buttonSize(height = if (primary) 66.dp else 56.dp, minWidth = 0.dp),
        colors = ButtonDefaults.buttonColors(containerColor = fill, contentColor = ink)) {
        Text(label, color = ink, style = if (primary) PicoTheme.typography.titleMedium else PicoTheme.typography.labelMedium)
    }
}
