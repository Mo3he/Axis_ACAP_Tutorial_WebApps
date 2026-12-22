import { getHistory, getSettings, saveSettings, watch } from "./server.js";
import { draw } from "./chart.js";

const $ = (id) => document.getElementById(id);
const form = $("settings");
const button = form.querySelector("button");
const KEEP = 60; // measurements in the chart

let settings; // as the app has them
let history = [];

function show() {
  const newest = history.at(-1);
  if (!newest || !settings) return;
  $("load").textContent = newest.load.toFixed(2);
  $("load").classList.toggle("high", newest.load > settings.limit);
  $("memory").textContent = `${newest.memory} MB memory available`;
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
  button.disabled = true;
}

function say(text, isError = false) {
  $("message").textContent = text;
  $("message").classList.toggle("high", isError);
}

form.addEventListener("input", () => {
  button.disabled = false;
  say("Not saved yet");
});

form.addEventListener("submit", async (event) => {
  event.preventDefault(); // no page load: the script sends the settings
  button.disabled = true;
  say("Saving");
  try {
    const { name, limit, every } = form.elements;
    const answer = await saveSettings({
      name: name.value,
      limit: limit.valueAsNumber,
      every: every.valueAsNumber,
    });
    useSettings(answer);
    fillForm();
    say("Saved");
  } catch (error) {
    button.disabled = false; // keep what you typed, so you can try again
    say(error.message, true);
  }
});

async function onState(connected) {
  $("connection").textContent = connected ? "Live" : "No connection to the app";
  if (!connected) return;
  // Also after a lost connection: fetch what the page missed.
  try {
    history = await getHistory();
    useSettings(await getSettings());
    if (button.disabled) fillForm(); // don't overwrite what you are typing
  } catch (error) {
    say(error.message, true);
  }
}

watch((values) => {
  history = [...history, values].slice(-KEEP);
  show();
}, onState);
