
import "./style.css";
import { supabase } from "./supabase.js";


let latestTableData = null;

function updateTableStatus(data) {
  latestTableData = data;

  const now = Date.now();
  const lastSeen = data.last_seen
    ? new Date(data.last_seen).getTime()
    : null;

  const isOffline =
    lastSeen === null || now - lastSeen > 3 * 60 * 1000;

  const isOccupied = data.status === "occupied";

  const releaseTime = data.occupied_till
    ? new Date(data.occupied_till).toLocaleTimeString("pl-PL", {
        hour: "2-digit",
        minute: "2-digit"
      })
    : null;

  const lastKnownStatus = isOccupied ? "Occupied" : "Free";

  const lastSeenHtml = lastSeen !== null
    ? `<p>Last seen: ${new Date(lastSeen).toLocaleString("pl-PL")}</p>`
    : `<p>Last seen: Unknown</p>`;

  // Check lunch-break hours using Warsaw local time.
  const parts = new Intl.DateTimeFormat("en-GB", {
    timeZone: "Europe/Warsaw",
    weekday: "short",
    hour: "2-digit",
    minute: "2-digit",
    hourCycle: "h23"
  }).formatToParts(new Date());

  const weekday = parts.find((part) => part.type === "weekday").value;
  const hour = Number(parts.find((part) => part.type === "hour").value);
  const minute = Number(parts.find((part) => part.type === "minute").value);

  const isWorkingDay = ["Mon", "Tue", "Wed", "Thu", "Fri"].includes(weekday);
  const minutesSinceMidnight = hour * 60 + minute;
  const isLunchBreak =
    isWorkingDay &&
    minutesSinceMidnight >= 12 * 60 &&
    minutesSinceMidnight < 13 * 60;

  let statusHtml = "";

  if (isLunchBreak) {
    statusHtml = `
      <div class="status-indicator offline">LUNCH BREAK</div>
      <p>Lunch break ends at 13:00.</p>
      ${isOffline
        ? `
          <p>Table is offline.</p>
          ${lastSeenHtml}
        `
        : ""
      }
    `;
  } else if (isOffline) {
    statusHtml = `
      <div class="status-indicator offline">OFFLINE</div>
      <p>
        Last known status:
        <span class="status-indicator small ${isOccupied ? "occupied" : "free"}">
          ${lastKnownStatus.toUpperCase()}
        </span>
      </p>
      ${isOccupied && releaseTime
        ? `<p>Scheduled release: ${releaseTime}</p>`
        : ""
      }
      ${lastSeenHtml}
    `;
  } else {
    statusHtml = `
      <div class="status-indicator ${isOccupied ? "occupied" : "free"}">
        ${isOccupied ? "OCCUPIED" : "FREE"}
      </div>
      ${isOccupied && releaseTime
        ? `<p>Booking ends at: ${releaseTime}</p>`
        : ""
      }
    `;
  }

  document.querySelector("#table-status").innerHTML = statusHtml;
}


function subscribeToTableChanges() {
  supabase
    .channel("foosball-status")
    .on(
      "postgres_changes",
      {
        event: "UPDATE",
        schema: "public",
        table: "foosball_table_status",
        filter: "table_id=eq.foosball"
      },
      (payload) => {
        console.log("Realtime update:", payload.new);
        updateTableStatus(payload.new);
      }
    )
    .subscribe((status) => {
      console.log("Realtime subscription:", status);
    });
}


async function loadTableStatus() {
  const { data, error } = await supabase
    .from("foosball_table_status")
    .select("*")
    .eq("table_id", "foosball")
    .single();

  if (error) {
    console.error("Supabase error:", error);
    return;
  }
  updateTableStatus(data);
}

document.querySelector("#app").innerHTML = `
  <main class="container">
    <h1>TechHub Table Status</h1>
    <div id="schedule-notice" class="schedule-notice" hidden>
      The system is scheduled to operate on weekdays from 7:00 to 17:00.
    </div>
    <div class="repair-notice">
      Device is in repair, should be available again 11.12.2026 in the afternoon
    </div>
    <div class="status-card">
      <p class="label">FOOSBALL TABLE</p>
      <div id="table-status">
        <h2>Connecting to Supabase...</h2>
      </div>
    </div>
  </main>
`;

function updateScheduleNotice() {
  const parts = new Intl.DateTimeFormat("en-GB", {
    timeZone: "Europe/Warsaw",
    weekday: "short",
    hour: "2-digit",
    hourCycle: "h23"
  }).formatToParts(new Date());

  const weekday = parts.find((part) => part.type === "weekday").value;
  const hour = Number(parts.find((part) => part.type === "hour").value);

  const isWorkingDay = ["Mon", "Tue", "Wed", "Thu", "Fri"].includes(weekday);
  const isWorkingHour = hour >= 7 && hour < 17;

  document.querySelector("#schedule-notice").hidden =
    isWorkingDay && isWorkingHour;
}

// Update schedule notice when the page becomes visible
document.addEventListener("visibilitychange", () => {
  if (!document.hidden) {
    loadTableStatus();
  }
});

subscribeToTableChanges();
loadTableStatus();
updateScheduleNotice();

//checking if the table is online every 15 sec
setInterval(() => {
  if (latestTableData) {
    updateTableStatus(latestTableData);
  }

  updateScheduleNotice();
}, 15 * 1000);