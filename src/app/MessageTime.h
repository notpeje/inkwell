#pragma once

// Durée d'un message dans la barre d'état (ms). Kept : jusqu'au message suivant.
enum class MessageTime { Kept = 0, Short = 3000, Normal = 5000, Long = 10000 };
