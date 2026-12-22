import { getHistory, getSettings, saveSettings, watch } from "./server.js";
import { draw } from "./chart.js";

const $ = (id) => document.getElementById(id);
const form = $("settings");
const button = form.querySelector("button");
const KEEP = 60; // measurements in the chart

let settings; // as the app has them
let history = [];
let connected = false;
let typed = false; // something in the form isn't saved yet
let saving = false;

function show() {
  const newest = history.at(-1);
  if (!newest || !settings) return;
  const high = newest.load > settings.limit;
  $("load").textContent = newest.load.toFixed(2);
  $("load").classList.toggle("high", high);
  // Also in words: not everyone sees the color.
  $("memory").textContent = `${high ? "above the limit, " : ""}${newest.memory} MB memory available`;
  draw($("chart"), history, settings.limit);
}

function useSettings(newSettings) {
  settings = newSettings;
  // textContent, never innerHTML: the name is text, whatever is in it.
  $("name").textContent = document.title = settings.name;
  show();
}

function fillForm() {
  for (const [name, value] of Object.entries(settings)) form.elements[name].value = value;
}

function say(text, isError = false) {
  $("message").textContent = text;
  $("message").classList.toggle("high", isError);
}

form.addEventListener("input", () => {
  typed = true;
  button.disabled = saving;
  say("Not saved yet");
});

form.addEventListener("submit", async (event) => {
  event.preventDefault(); // no page load: the script sends the settings
  if (saving) return;
  saving = button.disabled = true;
  typed = false;
  say("Saving");
  try {
    const { name, limit, every } = form.elements;
    const answer = await saveSettings({
      name: name.value,
      limit: limit.valueAsNumber,
      every: every.valueAsNumber,
    });
    useSettings(answer);
    if (!typed) fillForm(); // don't overwrite what you typed in the meantime
    say(typed ? "Not saved yet" : "Saved");
  } catch (error) {
    typed = true; // keep what you typed, so you can try again
    say(error.message, true);
  }
  saving = false;
  button.disabled = !typed;
});

// At the start, and after a lost connection: fetch what the page missed.
async function load() {
  if (!connected) return;
  try {
    const [older, newSettings] = await Promise.all([getHistory(), getSettings()]);
    const last = older.at(-1).time;
    history = [...older, ...history.filter((values) => values.time > last)].slice(-KEEP);
    useSettings(newSettings);
    if (!typed && !saving) fillForm();
    if (connected) $("connection").textContent = "Live";
  } catch (error) {
    if (connected) $("connection").textContent = error.message;
    setTimeout(load, 3000);
  }
}

watch(
  (values) => {
    if (values.time === history.at(-1)?.time) return; // it was in api/history already
    history = [...history, values].slice(-KEEP);
    show();
  },
  (isConnected) => {
    connected = isConnected;
    if (connected) load();
    else $("connection").textContent = "No connection to the app";
  },
);
