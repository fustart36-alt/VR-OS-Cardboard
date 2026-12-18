package com.vros.app.experiences

/**
 * Registro extensible de módulos y futuras experiencias/juegos VR nativos.
 * Permite escalar VR OS agregando nuevas escenas C++ (implementando vros::VrExperience)
 * o lanzadores de paquetes externos compatibles con Cardboard.
 */
data class VrExperienceEntry(
    val id: String,
    val title: String,
    val category: Category,
    val description: String,
    val builtIn: Boolean
) {
    enum class Category {
        SYSTEM_HOME,
        GAME,
        APP
    }
}

object VrExperienceRegistry {
    val entries: List<VrExperienceEntry> = listOf(
        VrExperienceEntry(
            id = "home_room_360",
            title = "Habitación VR 360°",
            category = VrExperienceEntry.Category.SYSTEM_HOME,
            description = "Entorno base 3D con menú flotante y seguimiento de cabeza Cardboard",
            builtIn = true
        ),
        VrExperienceEntry(
            id = "spatial_target_demo",
            title = "Prueba de objetivo 3D",
            category = VrExperienceEntry.Category.GAME,
            description = "Objetivo espacial 360° interactivo para validar mirada y disparo",
            builtIn = true
        )
    )
}
