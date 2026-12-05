// Confines Salvajes — registro de desarrollo
// Interacción mínima: fichas del bestiario y vistas previas animadas.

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

// Las animaciones pesan: solo se descargan al pedirlas
document.querySelectorAll(".vista__marco").forEach(function (marco) {
  var imagen = marco.querySelector("img");
  var boton = marco.querySelector(".vista__boton");

  marco.addEventListener("click", function () {
    var activa = marco.getAttribute("aria-pressed") !== "true";
    marco.setAttribute("aria-pressed", String(activa));
    imagen.src = activa ? marco.dataset.animacion : marco.dataset.portada;
    boton.textContent = activa ? "Parar" : "Ver animación";
  });
});
