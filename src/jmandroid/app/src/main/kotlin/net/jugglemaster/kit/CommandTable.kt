package net.jugglemaster.kit

import kotlinx.serialization.Serializable
import net.jugglemaster.engine.Native

/**
 * What the quick bar, the keyboard and the help screen can do, in the order they are shown (`jm_commands` in
 * jm_core.h): the groups, the commands with their keys, the quick controls and the default pins, by id. Titles
 * are the app's strings.
 */
@Serializable
data class CommandTable(
    val groups: List<String>,
    val commands: List<Command>,
    val quickControls: List<QuickControl>,
    val defaultPinned: List<String>,
) {
    @Serializable
    data class Command(val id: String, val group: String, val keys: List<String>, val needs: String? = null)

    @Serializable
    data class QuickControl(val id: String, val needs: String? = null)

    companion object {
        val shared: CommandTable = checkNotNull(Core.decode<CommandTable>(Native.commands())) {
            "jm_commands does not read"
        }
    }
}
