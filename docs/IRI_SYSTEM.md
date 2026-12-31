# IRI 2.0 Cloud Intelligence

IRI interpreta comunicaciones ficticias de radio en MFC. Emplea Gemini Decision 2 como modelo inicial, Decision 1 como alternativa y el reconocedor C++ que viene en el ASI como respaldo. Ambos modelos usan `POST /v1beta/decisions` de Gemini Developer API con preguntas cerradas. [Documentación oficial](https://aistudio.google.com/docs/decisions-api)

MFC separa destinatario y emisor según indicativos del catálogo en cabeceras como `Metro de RA811` y `RA811 para Metro`. Envía únicamente la parte operativa, normalizada y admitida por vocabulario cerrado. Conserva las palabras de negación y los signos de interrogación. Las frases con vocabulario desconocido, números fuera de la cabecera, nombres y datos de contacto pasan al reconocedor local. Habilita el envío real exclusivamente en canales de roleplay ficticio donde las comunicaciones puedan procesarse bajo los términos del nivel gratuito. [Términos de Gemini API](https://aistudio.google.com/docs/terms#unpaid-services)

La respuesta contiene candidatos para el catálogo de audio. MFC valida tipo, probabilidad, confianza, indicativos, canal y voz antes de devolver una secuencia. El cliente utiliza los audios KokoroTTS del paquete y sus colas de radio. El ASI descarta la respuesta si ya recurrió a C++. La ruta de cambios de estado sigue validando cada confirmación, el catálogo de unidades y estados y la autorización de la unidad. IRI Cloud carece de acceso a las operaciones de escritura del CAD.

MFC agrupa recepciones de distintos clientes durante 850 ms. El mismo cliente puede iniciar una nueva ocurrencia y la caché reutiliza la clasificación sin reutilizar el identificador de la comunicación. La caché admite 128 resultados durante 30 segundos. Las claves de correlación se conservan como hashes en memoria. Los límites de cuota estimados se comparten entre los modelos dentro del proceso de MFC y el contador diario se reinicia a medianoche del Pacífico o al reiniciar el proceso. El control de cuota de Google sigue aplicando al proyecto.

## Configuración en Dokploy

En Dokploy, abre la aplicación MFC del repositorio privado y su apartado **Environment**. Añade `GEMINI_API_KEY` como variable secreta de la aplicación, con una clave de Google AI Studio de un proyecto con cuota gratuita y facturación inactiva. Guarda los cambios y vuelve a desplegar MFC. El servidor lee la clave del entorno del proceso.

| Variable | Valor inicial |
| --- | --- |
| `IRI_CLOUD_ENABLED` | `false`. Cambia a `true` para habilitar el gateway. |
| `IRI_CLOUD_FREE_PROJECT_CONFIRMED` | `false`. Cambia a `true` tras comprobar el nivel gratuito y la facturación inactiva. |
| `IRI_CLOUD_FICTIONAL_TRAFFIC` | `false`. Mantén este valor para probar sólo comunicaciones sintéticas. |
| `IRI_CLOUD_MODEL` | `gemini-decision-2` o `gemini-decision-1`. |
| `IRI_CLOUD_TIMEOUT_MS` | `1600`, entre 250 y 4000. |
| `IRI_CLOUD_RPM` / `IRI_CLOUD_TPM` / `IRI_CLOUD_RPD` | `200` / `50000` / `10000`. Reduce los valores si la cuota disponible es menor. |

Abre **Settings → IRI 2.0 — Cloud Intelligence** en un CAD autenticado. El interruptor activa IRI para ese ASI. La sección muestra proveedor, modelo, consultas, latencia, cuota estimada, aciertos de caché, errores y respaldo. **Test classification** envía una muestra sintética predefinida y presenta el resultado sin aplicar estados ni reproducir audio.

El corpus reproducible está en `server/scripts/eval-iri.js`. La evaluación compara intenciones esperadas contra las devueltas por los modelos y por el reconocedor C++ de `tests/radio06.cpp`. Usa únicamente una clave de proyecto gratuito en el entorno del proceso de pruebas.

## Evaluación automatizada de 1.6.0

100 comunicaciones sintéticas en 50 pares, con una variante de calibración y otra de evaluación por par. Se midió precisión por intención como verdaderos positivos entre todas las intenciones detectadas. Para Gemini, la latencia incluye petición y validación de respuesta, y excluye las esperas voluntarias de cuota. C++ mide solamente el reconocimiento en el host de pruebas.

| Motor | Precisión | Recuperación | Falsos positivos | Omitidas | Coincidencias exactas | Media | P95 | Errores | Consultas / tokens de entrada |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Decision 2 | 95,3 % | 72,6 % | 3 | 23 | 77/100 | 287 ms | 417 ms | 0 | 100 / 210.992 |
| Decision 1 | 93,3 % | 50,0 % | 3 | 42 | 58/100 | 312 ms | 526 ms | 0 | 100 / 226.641 |
| C++ | 85,7 % | 57,1 % | 8 | 36 | 65/100 | 1,08 ms | 1,91 ms | 0 | 0 / 0 |

Los umbrales generales son 0,94 para Decision 2 y 0,96 para Decision 1. Se admite 0,88 si una frase directa y afirmativa corrobora la llegada o ventilación. En las 50 variantes de evaluación, la precisión y recuperación fueron 93,5 % y 69,0 % para Decision 2, y 94,7 % y 42,9 % para Decision 1. La comparación usó las 100 frases sintéticas por modelo para medir los clasificadores. El filtro conservador de producción admitió 73 de las 100 muestras para consulta cloud. Las demás seguirían por C++.
