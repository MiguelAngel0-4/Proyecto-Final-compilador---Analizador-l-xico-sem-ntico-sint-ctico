// Esperar a que el DOM esté listo
document.addEventListener('DOMContentLoaded', function() {
    
    // Obtener referencias a los elementos
    const btnCompilar = document.querySelector('.btn-compile');
    const codigoFuente = document.getElementById('codigoFuente');
    const resultadoLexico = document.getElementById('lexico');
    const resultadoSintactico = document.getElementById('sintactico');
    const resultadoSemantico = document.getElementById('semantico');
    const resultadoValidaciones = document.getElementById('validaciones');

    // Función para compilar
    async function compilar() {
        const codigo = codigoFuente.value;

        // Validar que haya código
        if (!codigo.trim()) {
            alert('⚠️ Por favor, escribe código antes de compilar');
            return;
        }

        // Mostrar mensaje de carga
        btnCompilar.textContent = 'Compilando...';
        btnCompilar.disabled = true;

        resultadoLexico.textContent = '⏳ Analizando...';
        resultadoSintactico.textContent = '⏳ Analizando...';
        resultadoSemantico.textContent = '⏳ Analizando...';
        resultadoValidaciones.textContent = '⏳ Validando...';

        try {
            // Enviar petición al backend
            const response = await fetch('http://localhost:8080/api/compilar', {
                method: 'POST',
                headers: {
                    'Content-Type': 'text/plain'
                },
                body: codigo
            });

            // Verificar que la respuesta sea exitosa
            if (!response.ok) {
                throw new Error(`Error del servidor: ${response.status}`);
            }

            // Obtener la respuesta JSON
            const resultado = await response.json();

            // Mostrar resultados con animación
            setTimeout(() => {
                resultadoLexico.textContent = resultado.lexico;
            }, 100);

            setTimeout(() => {
                resultadoSintactico.textContent = resultado.sintactico;
            }, 200);

            setTimeout(() => {
                resultadoSemantico.textContent = resultado.semantico;
            }, 300);

            setTimeout(() => {
                resultadoValidaciones.textContent = resultado.validaciones;
            }, 400);

            console.log('✓ Compilación exitosa');

        } catch (error) {
            console.error('Error:', error);
            
            const mensajeError = '❌ ERROR DE CONEXIÓN\n\n' +
                                'No se pudo conectar con el servidor.\n' +
                                'Asegúrate de que el servidor C++ esté ejecutándose en el puerto 8080.';
            
            resultadoLexico.textContent = mensajeError;
            resultadoSintactico.textContent = mensajeError;
            resultadoSemantico.textContent = mensajeError;
            resultadoValidaciones.textContent = mensajeError;
            
            alert('⚠️ Error de conexión con el servidor');
        } finally {
            // Restaurar botón
            btnCompilar.textContent = 'Compilar';
            btnCompilar.disabled = false;
        }
    }

    // Asignar evento al botón
    btnCompilar.addEventListener('click', compilar);

    // Permitir compilar con Ctrl+Enter
    codigoFuente.addEventListener('keydown', function(e) {
        if (e.ctrlKey && e.key === 'Enter') {
            compilar();
        }
    });

    console.log('🚀 Frontend del compilador listo');
    console.log('💡 Tip: Puedes usar Ctrl+Enter para compilar rápidamente');
});