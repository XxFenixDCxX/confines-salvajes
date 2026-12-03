// Confines Salvajes — registro de desarrollo
// Interacción mínima: abrir/cerrar las fichas del bestiario.

document.querySelectorAll(".ficha").forEach(function (ficha) {
  function toggle() {
    ficha.classList.toggle("abierta");
  }

  ficha.addEventListener("click", toggle);

  ficha.addEventListener("keydown", function (event) {
    if (event.key === "Enter" || event.key === " ") {
      event.preventDefault();
      toggle();
    }
  });
});
