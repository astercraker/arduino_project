#!/bin/bash
# Script para limpiar el caché de Arduino IDE

echo "🧹 Limpiando caché de Arduino IDE..."

# Limpiar caché de compilación
CACHE_DIR="$HOME/Library/Caches/arduino/sketches"

if [ -d "$CACHE_DIR" ]; then
    echo "📂 Encontrado directorio de caché: $CACHE_DIR"
    echo "📊 Espacio usado antes de limpiar:"
    du -sh "$CACHE_DIR"
    
    echo ""
    echo "🗑️  Eliminando caché..."
    rm -rf "$CACHE_DIR"/*
    
    echo "✅ Caché limpiado exitosamente!"
    echo ""
    echo "💡 Ahora cierra y abre Arduino IDE antes de compilar."
else
    echo "❌ No se encontró el directorio de caché"
fi

