package com.haylen.plugins.watchcompanion.wear

import android.net.Uri
import androidx.compose.foundation.Image
import androidx.compose.foundation.layout.BoxScope
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.RowScope
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.size
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.unit.dp
import androidx.navigation.NavHostController
import androidx.wear.compose.foundation.lazy.TransformingLazyColumn
import androidx.wear.compose.foundation.lazy.items
import androidx.wear.compose.foundation.lazy.rememberTransformingLazyColumnState
import androidx.wear.compose.material3.AppScaffold
import androidx.wear.compose.material3.Button
import androidx.wear.compose.material3.LinearProgressIndicator
import androidx.wear.compose.material3.ListHeader
import androidx.wear.compose.material3.MaterialTheme
import androidx.wear.compose.material3.ScreenScaffold
import androidx.wear.compose.material3.SwitchButton
import androidx.wear.compose.material3.Text
import androidx.wear.compose.navigation.SwipeDismissableNavHost
import androidx.wear.compose.navigation.composable
import androidx.wear.compose.navigation.rememberSwipeDismissableNavController

// The screens of the phone in Compose for Wear OS: the first screen of the list opens the app, a link opens its screen above it and a swipe goes back.
object WatchCompanionScreens {
    private const val ROOT = "root"
    private const val SCREEN = "screen"

    @Composable
    fun App(link: WatchCompanionLink) {
        MaterialTheme {
            AppScaffold {
                val navigation = rememberSwipeDismissableNavController()
                SwipeDismissableNavHost(navController = navigation, startDestination = ROOT) {
                    composable(ROOT) { Screen(link, link.screens.firstOrNull(), navigation) }
                    composable("$SCREEN/{id}") { entry -> Screen(link, link.screen(entry.arguments?.getString("id")), navigation) }
                }
            }
        }
    }

    @Composable
    fun Screen(link: WatchCompanionLink, screen: WatchCompanionScreen?, navigation: NavHostController) {
        val state = rememberTransformingLazyColumnState()
        val empty = stringResource(R.string.watch_companion_empty)
        ScreenScaffold(scrollState = state) { padding ->
            TransformingLazyColumn(state = state, contentPadding = padding) {
                val title = screen?.title
                if (title != null) {
                    item { ListHeader { Text(title) } }
                }
                if (screen == null) {
                    item { Text(empty) }
                } else {
                    items(screen.items, key = { it.id }) { item -> Item(link, screen.id, item, navigation) }
                }
                val answer = link.answer
                if (answer != null) {
                    item { Text(answer, style = MaterialTheme.typography.bodySmall) }
                }
            }
        }
    }

    @Composable
    fun Item(link: WatchCompanionLink, screen: String, item: WatchCompanionScreen.Item, navigation: NavHostController) {
        val detail = item.detail
        val secondary: (@Composable RowScope.() -> Unit)? = if (detail == null) null else { { Text(detail) } }
        val picture = item.image?.let { link.images[it] }
        val wide = Modifier.fillMaxWidth()

        when (item.kind) {
            WatchCompanionScreen.Kind.TEXT -> Text(item.text.orEmpty(), modifier = wide, style = style(item.style))
            WatchCompanionScreen.Kind.BUTTON -> {
                val icon: (@Composable BoxScope.() -> Unit)? = if (picture == null) null else { { Image(bitmap = picture, contentDescription = null, modifier = Modifier.size(24.dp)) } }
                Button(onClick = { link.send(screen, item, null) }, modifier = wide, secondaryLabel = secondary, icon = icon) { Text(item.title.orEmpty()) }
            }
            WatchCompanionScreen.Kind.TOGGLE -> {
                val checked = link.isOn(screen, item.id) ?: item.on
                SwitchButton(checked = checked, onCheckedChange = { on -> link.send(screen, item, on) }, modifier = wide) { Text(item.title.orEmpty()) }
            }
            WatchCompanionScreen.Kind.GAUGE -> Column(modifier = wide) {
                Text(item.title.orEmpty())
                LinearProgressIndicator(progress = { item.fraction })
                item.text?.let { Text(it, style = MaterialTheme.typography.bodySmall) }
            }
            WatchCompanionScreen.Kind.IMAGE -> picture?.let { Image(bitmap = it, contentDescription = item.description, modifier = wide) }
            WatchCompanionScreen.Kind.LINK -> Button(onClick = { navigation.navigate("$SCREEN/${Uri.encode(item.screen)}") }, modifier = wide, secondaryLabel = secondary) { Text(item.title.orEmpty()) }
        }
    }

    @Composable
    private fun style(style: WatchCompanionScreen.Style): TextStyle = when (style) {
        WatchCompanionScreen.Style.TITLE -> MaterialTheme.typography.titleMedium
        WatchCompanionScreen.Style.BODY -> MaterialTheme.typography.bodyMedium
        WatchCompanionScreen.Style.CAPTION -> MaterialTheme.typography.bodySmall
    }
}
