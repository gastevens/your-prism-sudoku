"use strict";

(() => {
  const canvas = document.getElementById("mainCanvas");
  const controller = document.getElementById("controller");
  const startup = document.getElementById("startup");
  const status = document.getElementById("player-status");
  const retry = document.getElementById("reload");
  const saveMessage = document.getElementById("save-message");
  const pointers = new Map();
  const active = new Map();
  let ready = false;

  function failed(message) {
    ready = false;
    startup.hidden = false;
    status.textContent = message || "The game could not start.";
    retry.hidden = false;
  }

  window.addEventListener("prism-ready", () => {
    ready = true;
    startup.hidden = true;
  });
  window.addEventListener("prism-error", (event) => failed(event.detail));
  window.addEventListener("prism-save-unavailable", (event) => {
    saveMessage.textContent = event.detail || "Progress can only be kept until this tab closes.";
    saveMessage.hidden = false;
  });
  window.addEventListener("error", (event) => {
    if (event.target instanceof HTMLScriptElement) {
      failed("The player could not load. Check your connection and try again.");
    }
  }, true);

  function send(key, down) {
    window.dispatchEvent(new KeyboardEvent(down ? "keydown" : "keyup", {
      key, bubbles: true, cancelable: true
    }));
  }

  // The handheld samples controls once per frame. Even a quick click should
  // span several frames; two fingers may hold different controls together.
  function press(button) {
    const input = {button, time: performance.now()};
    let held = active.get(button);
    if (!held) {
      held = new Set();
      active.set(button, held);
      send(button.dataset.key, true);
      button.classList.add("is-down");
    }
    held.add(input);
    return input;
  }

  function release(input, immediate = false) {
    if (!input) return;
    const complete = () => {
      const held = active.get(input.button);
      if (!held || !held.delete(input) || held.size) return;
      send(input.button.dataset.key, false);
      input.button.classList.remove("is-down");
      active.delete(input.button);
    };
    const wait = 64 - (performance.now() - input.time);
    if (immediate || wait <= 0) complete();
    else window.setTimeout(complete, wait);
  }

  controller.addEventListener("pointerdown", (event) => {
    const button = event.target.closest("button[data-key]");
    if (!ready || !button || event.button !== 0) return;
    event.preventDefault();
    canvas.focus({preventScroll: true});
    button.setPointerCapture(event.pointerId);
    pointers.set(event.pointerId, press(button));
  });

  controller.addEventListener("pointermove", (event) => {
    const old = pointers.get(event.pointerId);
    if (!old || !old.button.closest(".dpad")) return;
    const next = document.elementFromPoint(event.clientX, event.clientY)?.closest(".dpad button");
    if (next && next !== old.button) {
      release(old, true);
      pointers.set(event.pointerId, press(next));
    }
  });

  function finishPointer(event) {
    const input = pointers.get(event.pointerId);
    pointers.delete(event.pointerId);
    release(input, event.type === "pointercancel");
  }
  controller.addEventListener("pointerup", finishPointer);
  controller.addEventListener("pointercancel", finishPointer);
  controller.addEventListener("lostpointercapture", finishPointer);

  // Keyboard and assistive technologies can activate each native button.
  controller.addEventListener("click", (event) => {
    const button = event.target.closest("button[data-key]");
    if (ready && button && event.detail === 0) release(press(button));
  });
  window.addEventListener("blur", () => {
    pointers.clear();
    for (const held of active.values()) {
      for (const input of held) release(input, true);
    }
  });
})();
