// 1. Load the Firebase functions we need from Google's servers
import { initializeApp } from "https://www.gstatic.com/firebasejs/10.12.2/firebase-app.js";
import {
  getDatabase,
  ref,
  onValue,
  set,
  serverTimestamp,
  query,
  limitToLast,
} from "https://www.gstatic.com/firebasejs/10.12.2/firebase-database.js";

// NEW: login functions
import {
  getAuth,
  signInWithEmailAndPassword,
  onAuthStateChanged,
  signOut,
} from "https://www.gstatic.com/firebasejs/10.12.2/firebase-auth.js";

// TODO: Add SDKs for Firebase products that you want to use
// https://firebase.google.com/docs/web/setup#available-libraries

// Your web app's Firebase configuration
const firebaseConfig = {
  apiKey: "AIzaSyDpBAkYgy0x4wKcD6xcFnepK9i0NnklHxQ",
  authDomain: "smart-classroom-d487a.firebaseapp.com",
  databaseURL:
    "https://smart-classroom-d487a-default-rtdb.europe-west1.firebasedatabase.app",
  projectId: "smart-classroom-d487a",
  storageBucket: "smart-classroom-d487a.firebasestorage.app",
  messagingSenderId: "1055143125923",
  appId: "1:1055143125923:web:08dcb58ebad5aa5cdb3016",
};

// Initialize Firebase
const app = initializeApp(firebaseConfig);
const db = getDatabase(app);
const auth = getAuth(app);

// when login is submitted
document.getElementById("login-form").addEventListener("submit", async (e) => {
  e.preventDefault();

  const email = document.getElementById("email").value;
  const password = document.getElementById("password").value;

  try {
    await signInWithEmailAndPassword(auth, email, password);
    document.getElementById("login-error").textContent = "";
  } catch (error) {
    document.getElementById("login-error").textContent =
      "Wrong email or password";
    console.log(error);
  }
});

// when auth state changes (user logs in or out)
onAuthStateChanged(auth, (user) => {
  if (user) {
    // logged in: hide the form, show the dashboard
    document.getElementById("login-section").hidden = true;
    document.getElementById("dashboard").hidden = false;
    document.getElementById("user-email").textContent = user.email;
    startLiveData();
    if (!climateChart) createCharts();
    startHistory();
  } else {
    // logged out: show the form, hide the dashboard
    document.getElementById("login-section").hidden = false;
    document.getElementById("dashboard").hidden = true;
    if (stopStatus) {
      // NEW: stop listening after logout
      stopStatus();
      stopStatus = null;
    }
    if (stopHistory) {
      stopHistory();
      stopHistory = null;
    }
  }
});

// when logout button is clicked
document.getElementById("logout-btn").addEventListener("click", async () => {
  signOut(auth);
});

// set the text
function setText(id, text) {
  document.getElementById(id).textContent = text;
}

// ---------- live data ----------
let stopStatus = null; // will hold the function that stops listening
let currentStatus = null; // will hold the current status object
function startLiveData() {
  const statusRef = ref(db, "classroom/status");

  // onValue runs once now, and AGAIN every time the data changes
  stopStatus = onValue(statusRef, (snapshot) => {
    const status = snapshot.val(); // the data as a normal JavaScript object
    if (status === null) return; // nothing in the database yet
    showStatus(status);
  });
}

function showStatus(status) {
  currentStatus = status; // store the current status
  setText("temp", `${status.temp.toFixed(1)} °C`);
  setText("hum", `${Math.round(status.hum)} %`);

  setText("light", status.light);
  setText("light-sub", status.light < 400 ? "Dark" : "Bright");

  setText("noise", status.noise);
  if (status.noise >= 150) {
    setText("noise-sub", "Too loud");
  } else if (status.noise >= 20) {
    setText("noise-sub", "Talking");
  } else {
    setText("noise-sub", "Quiet");
  }

  setText("room", status.occupied === 1 ? "Occupied" : "Empty");
  setText("room-sub", `Motion: ${status.motion === 1 ? "yes" : "no"}`);

  const time = new Date(status.updatedAt).toLocaleTimeString();
  setText("updated", `Last update: ${time}`);

  document.querySelectorAll(".control").forEach((button) => {
    const device = button.dataset.device;
    const isOn = status[device] === 1;

    button.classList.toggle("on", isOn); // add "on" if true, remove if false
    button.classList.remove("pending"); // device answered, stop waiting

    if (device === "window") {
      button.querySelector("b").textContent = isOn ? "OPEN" : "CLOSED";
    } else {
      button.querySelector("b").textContent = isOn ? "ON" : "OFF";
    }
  });
  document.getElementById("auto-toggle").checked = status.auto === 1;
  setText(
    "mode-text",
    status.auto === 1
      ? "Automatic: the classroom controls itself. Pressing a button switches to manual."
      : "Manual: devices change only when you press a button.",
  );
  checkAlerts(status);
}

// ---------- charts ----------
let climateChart = null;
let usageChart = null;
let stopHistory = null;
let lightNoiseChart = null;
let lastAlertTime = 0;

function createCharts() {
  climateChart = new Chart(document.getElementById("chart-climate"), {
    type: "line",
    data: {
      labels: [], // times on the x axis (filled in later)
      datasets: [
        {
          label: "Temperature (°C)",
          data: [],
          borderColor: "#e8590c",
          yAxisID: "yTemp",
        },
        {
          label: "Humidity (%)",
          data: [],
          borderColor: "#1c7ed6",
          yAxisID: "yHum",
        },
      ],
    },
    options: {
      responsive: true,
      maintainAspectRatio: false, // use the height from .chart-box
      animation: false,
      elements: { point: { radius: 0 } }, // smooth line, no dots
      scales: {
        yTemp: { position: "left" },
        yHum: { position: "right", grid: { drawOnChartArea: false } },
      },
    },
  });

  usageChart = new Chart(document.getElementById("chart-usage"), {
    type: "line",
    data: {
      labels: [],
      datasets: [
        {
          label: "Occupied",
          data: [],
          borderColor: "#2f9e44",
          backgroundColor: "rgba(47, 158, 68, 0.2)",
          fill: true,
          stepped: true,
        },
        {
          label: "Lights on",
          data: [],
          borderColor: "#f59f00",
          stepped: true,
          borderDash: [6, 4],
        },
      ],
    },
    options: {
      responsive: true,
      maintainAspectRatio: false,
      animation: false,
      elements: { point: { radius: 0 } },
      scales: { y: { min: 0, max: 1.2, ticks: { stepSize: 1 } } },
    },
  });
  lightNoiseChart = new Chart(document.getElementById("chart-environment"), {
    type: "line",
    data: {
      labels: [], // times on the x axis (filled in later)
      datasets: [
        {
          label: "Light level",
          data: [],
          borderColor: "#f59f00",
          yAxisID: "yLight",
        },
        {
          label: "Noise level",
          data: [],
          borderColor: "#e8590c",
          yAxisID: "yNoise",
        },
      ],
    },
    options: {
      responsive: true,
      maintainAspectRatio: false, // use the height from .chart-box
      animation: false,
      elements: { point: { radius: 0 } }, // smooth line, no dots
      scales: {
        yLight: { position: "left" },
        yNoise: { position: "right", grid: { drawOnChartArea: false } },
      },
    },
  });
}

function startHistory() {
  // only the newest 180 readings = last 3 hours at one reading per minute
  const historyQuery = query(ref(db, "classroom/history"), limitToLast(180));

  stopHistory = onValue(historyQuery, (snapshot) => {
    const history = [];
    snapshot.forEach((child) => {
      history.push(child.val()); // keeps the readings in time order
    });
    showCharts(history);
    analyse(history);
  });
}

function showCharts(history) {
  // x axis: the time of each reading, e.g. "09:15"
  const labels = history.map((h) =>
    new Date(h.ts).toLocaleTimeString([], {
      hour: "2-digit",
      minute: "2-digit",
    }),
  );

  climateChart.data.labels = labels;
  climateChart.data.datasets[0].data = history.map((h) => h.temp);
  climateChart.data.datasets[1].data = history.map((h) => h.hum);
  climateChart.update();

  usageChart.data.labels = labels;
  usageChart.data.datasets[0].data = history.map((h) => h.occupied);
  usageChart.data.datasets[1].data = history.map((h) => h.lights);
  usageChart.update();

  lightNoiseChart.data.labels = labels;
  lightNoiseChart.data.datasets[0].data = history.map((h) => h.light);
  lightNoiseChart.data.datasets[1].data = history.map((h) => h.noise);
  lightNoiseChart.update();
}

// ---------- controls ----------

// website name -> command name the UNO understands
const COMMANDS = {
  lights: "LIGHT",
  fan: "FAN",
  window: "WINDOW",
  buzzer: "BUZZER",
};

// write a command where the NodeMCU is listening
function sendCommand(name, value) {
  const command = `${name}:${value}`; // e.g. "LIGHT:1"
  set(ref(db, "classroom/commands/last"), {
    cmd: command,
    by: auth.currentUser.email, // who sent it
    ts: serverTimestamp(), // when (Firebase fills in the time)
  });
}

// one click handler for all four buttons
document.querySelectorAll(".control").forEach((button) => {
  button.addEventListener("click", () => {
    const device = button.dataset.device;
    // if it's on now, turn it off, and the other way round
    const newValue = currentStatus && currentStatus[device] === 1 ? 0 : 1;

    button.classList.add("pending");
    sendCommand(COMMANDS[device], newValue);
  });
});

// automatic mode checkbox
document.getElementById("auto-toggle").addEventListener("change", (event) => {
  sendCommand("AUTO", event.target.checked ? 1 : 0);
});

// analysis

const LIGHTS_WATTS = 400; // the classroom has 20W LED lights
const PRICE_PER_KWH = 1000; // electricity costs 20 cents per kWh

function analyse(history) {
  if (history.length < 2) return;

  const minutes = history.length; // one reading per minute

  let tempSum = 0;
  let humSum = 0;
  let minTemp = Infinity;
  let maxTemp = -Infinity;
  let occupiedMinutes = 0;
  let lightsMinutes = 0;
  let wastedMinutes = 0; // lights on while nobody is there

  for (const h of history) {
    tempSum += h.temp;
    humSum += h.hum;
    minTemp = Math.min(minTemp, h.temp);
    maxTemp = Math.max(maxTemp, h.temp);
    if (h.occupied) {
      occupiedMinutes++;
    }
    if (h.lights) {
      lightsMinutes++;
    }
    if (h.lights && !h.occupied) {
      wastedMinutes++;
    }
  }

  const avgTemp = tempSum / minutes;
  const avgHum = humSum / minutes;
  const percent = (part) => Math.round((part / minutes) * 100);

  // energy
  const kW = LIGHTS_WATTS / 1000; // convert watts to kilowatts
  const kWhUsed = (lightsMinutes / 60) * kW;
  const kWhWithoutSystem = (minutes / 60) * kW;
  const kWhSaved = kWhWithoutSystem - kWhUsed;
  const savedPercent = Math.round((kWhSaved / kWhWithoutSystem) * 100);

  // per month: 10 hours a day, 22 school days
  const kWhPerMonth = (kWhSaved / (minutes / 60)) * 10 * 22;

  setText("an-temp", `${avgTemp.toFixed(1)} °C`);
  setText("an-hum", `${Math.round(avgHum)} %`);
  setText("an-occupied", `${percent(occupiedMinutes)} %`);
  setText("an-wasted", `${wastedMinutes} min`);
  setText("an-saved", `${kWhSaved.toFixed(2)} kWh (${savedPercent}%)`);
  setText("an-money", `${Math.round(kWhSaved * PRICE_PER_KWH)} UZS`);
  setText(
    "an-info",
    `Based on ${minutes} readings (${(minutes / 60).toFixed(1)} hours).`,
  );

  // insight
  const insights = [];

  if (wastedMinutes > 0) {
    insights.push(
      `Lights were on in an empty room for ${wastedMinutes} minutes (${percent(wastedMinutes)}% of the time). Automatic mode prevents this.`,
    );
  }
  if (percent(occupiedMinutes) < 80) {
    insights.push(
      `The room was empty ${100 - percent(occupiedMinutes)}% of the time. Lights and fan should be off then.`,
    );
  }
  if (maxTemp >= 28) {
    insights.push(
      `Temperature reached ${maxTemp.toFixed(1)} °C. The room needs more ventilation.`,
    );
  }
  if (avgHum >= 60) {
    insights.push(
      `Average humidity is ${Math.round(avgHum)}%. Open the window more often.`,
    );
  }
  insights.push(
    `At this rate, one classroom saves about ${kWhPerMonth.toFixed(1)} kWh per month (${Math.round(kWhPerMonth * PRICE_PER_KWH)} UZS).`,
  );

  // show them as a list
  const list = document.getElementById("insights");
  list.innerHTML = ""; // remove the old list
  for (const text of insights) {
    const item = document.createElement("li");
    item.textContent = text;
    list.appendChild(item);
  }
}

// text to speech
function speak(text) {
  const message = new SpeechSynthesisUtterance(text);
  message.lang = "en-US";
  speechSynthesis.cancel(); // stop anything it was still saying
  speechSynthesis.speak(message);
}


// speech to text
const SpeechRecognition = window.SpeechRecognition || window.webkitSpeechRecognition;
let recognition = null;
let listening = false;

if (SpeechRecognition) {
  recognition = new SpeechRecognition();
  recognition.lang = "en-US";
  recognition.continuous = true;   

  // runs every time a sentence has been recognised
  recognition.onresult = (event) => {
    if (speechSynthesis.speaking) return;  // don't react to our own voice
    const last = event.results[event.results.length - 1];
    const text = last[0].transcript.toLowerCase().trim();
    setText("voice-text", `You said: "${text}"`);
    handleVoice(text);
  };

  // Chrome stops by itself after some silence, so restart if we still want to listen
  recognition.onend = () => {
    if (listening) recognition.start();
  };
} else {
  setText("voice-text", "Voice control needs Google Chrome or Microsoft Edge.");
}
document.getElementById("voice-btn").addEventListener("click", () => {
  if (!recognition) return;
  const button = document.getElementById("voice-btn");

  listening = !listening;  // switch between true and false
  if (listening) {
    recognition.start();
    button.textContent = "⏹ Stop listening";
    button.classList.add("listening");
  } else {
    recognition.stop();
    button.textContent = "🎤 Start voice control";
    button.classList.remove("listening");
  }
});

// turn a sentence into a command
function handleVoice(text) {
  const off = text.includes(" off");
  const on = text.includes(" on");

  if (text.includes("light")) {
    if (off) { sendCommand("LIGHT", 0); speak("Turning the lights off."); }
    else if (on) { sendCommand("LIGHT", 1); speak("Turning the lights on."); }
  } else if (text.includes("fan")) {
    if (off) { sendCommand("FAN", 0); speak("Turning the fan off."); }
    else if (on) { sendCommand("FAN", 1); speak("Turning the fan on."); }
  } else if (text.includes("window")) {
    if (text.includes("open")) { sendCommand("WINDOW", 1); speak("Opening the window."); }
    else if (text.includes("close")) { sendCommand("WINDOW", 0); speak("Closing the window."); }
  } else if (text.includes("alarm")) {
    if (off) { sendCommand("BUZZER", 0); speak("Alarm off."); }
    else if (on) { sendCommand("BUZZER", 1); speak("Alarm on."); }
  } else if (text.includes("automatic")) {
    sendCommand("AUTO", 1); speak("Automatic mode on.");
  } else if (text.includes("manual")) {
    sendCommand("AUTO", 0); speak("Manual mode on.");
  } else if (text.includes("status") || text.includes("report")) {
    speak(statusReport());
  } else {
    speak("Sorry, I did not understand.");
  }
}

// a sentence describing the room, for "status report"
function statusReport() {
  if (!currentStatus) return "I have no data from the classroom yet.";
  const s = currentStatus;
  return `The classroom is ${s.occupied === 1 ? "occupied" : "empty"}. ` +
    `Temperature is ${Math.round(s.temp)} degrees and humidity ${Math.round(s.hum)} percent. ` +
    `Lights are ${s.lights === 1 ? "on" : "off"}, and the window is ${s.window === 1 ? "open" : "closed"}.`;
}


function checkAlerts(status) {
  if (!document.getElementById("spoken-alerts").checked) return;
  if (Date.now() - lastAlertTime < 60000) return;  // at most one alert per minute

  if (status.temp >= 35) {
    speak(`Warning. The classroom temperature is ${Math.round(status.temp)} degrees.`);
    lastAlertTime = Date.now();
  } else if (status.lights === 1 && status.occupied === 0) {
    speak("Warning. The lights are on in an empty classroom.");
    lastAlertTime = Date.now();
  }
}

// Camera and object detection
let model = null;
let cameraStream = null;
let cameraOn = false;
let lastSentCount = null;
let lastSentTime = 0;

const video = document.getElementById("camera-video");
const canvas = document.getElementById("camera-canvas");
const ctx = canvas.getContext("2d");  // the "pen" for drawing on the canvas


document.getElementById("camera-btn").addEventListener("click", () => {
  if (cameraOn) {
    stopCamera();
  } else {
    startCamera();
  }
});

// starts the camera 
async function startCamera() {
  try {
    // 1. load the model (a few MB, only the first time)
    if (!model) {
      setText("camera-state", "Loading AI model...");
      model = await cocoSsd.load();
    }

    // 2. ask the browser for the webcam
    setText("camera-state", "Starting camera...");
    cameraStream = await navigator.mediaDevices.getUserMedia({ video: true });
    video.srcObject = cameraStream;
    await video.play();

    // 3. make the canvas the same size as the video image
    canvas.width = video.videoWidth;
    canvas.height = video.videoHeight;

    cameraOn = true;
    setText("camera-state", "Detecting");
    document.getElementById("camera-btn").textContent = "⏹ Stop camera";
    detect();
  } catch (error) {
    setText("camera-state", "Camera error: " + error.message);
  }
}

// runs every half second while the camera is on
async function detect() {
  if (!cameraOn) return;

  const predictions = await model.detect(video);  // the AI looks at the current frame

  // keep only people the model is at least 60% sure about
  const people = predictions.filter((p) => p.class === "person" && p.score > 0.6);

  drawBoxes(people);
  setText("people-count", people.length);
  sendPeopleCount(people.length);

  setTimeout(detect, 500);  // run again in 500 ms
}


function drawBoxes(people) {
  ctx.clearRect(0, 0, canvas.width, canvas.height);  // remove the old boxes
  ctx.lineWidth = 4;
  ctx.strokeStyle = "#40c057";
  ctx.fillStyle = "#40c057";
  ctx.font = "bold 20px sans-serif";

  for (const person of people) {
    const [x, y, width, height] = person.bbox;  // box position and size
    ctx.strokeRect(x, y, width, height);
    ctx.fillText(`person ${Math.round(person.score * 100)}%`, x + 4, y + 22);
  }
}

// send the count to Firebase -> NodeMCU -> UNO
function sendPeopleCount(count) {
  // only when it changes, or every 3 s so the UNO keeps trusting it
  if (count !== lastSentCount || Date.now() - lastSentTime > 3000) {
    set(ref(db, "classroom/camera"), { people: count, ts: serverTimestamp() });
    lastSentCount = count;
    lastSentTime = Date.now();
  }
}

function stopCamera() {
  cameraOn = false;
  if (cameraStream) {
    cameraStream.getTracks().forEach((track) => track.stop());  // turn the webcam off
    cameraStream = null;
  }
  ctx.clearRect(0, 0, canvas.width, canvas.height);
  setText("camera-state", "Off");
  setText("people-count", "-");
  document.getElementById("camera-btn").textContent = "📷 Start camera";
}