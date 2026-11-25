
import "./style.css";
import { supabase } from "./supabase.js";


let latestTableData = null;

function updateTableStatus(data) {
  latestTableData = data;
  const now = Date.now();
  const lastSeen = data.last_seen ? new Date(data.last_seen).getTime() : null;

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

  let statusHtml = "";

  if (isOffline) {
    statusHtml = `
      <div class="status-indicator offline">OFFLINE</div>
      <p>Last known status: ${lastKnownStatus}</p>
      ${isOccupied && releaseTime
        ? `<p>Reservation was supposed to end at: ${releaseTime}</p>`
        : ""
      }
    `;
  } else {
    statusHtml = `
      <div class="status-indicator ${isOccupied ? "occupied" : "free"}">
        ${isOccupied ? "OCCUPIED" : "FREE"}
      </div>
      ${isOccupied && releaseTime
        ? `<p>Planned release: ${releaseTime}</p>`
        : ""
      }
    `;
  }

  document.querySelector("#table-status").innerHTML = `
    ${statusHtml}
    <p>Last update: ${new Date(data.updated_at).toLocaleString("pl-PL")}</p>
  `;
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
      The system is scheduled to operate on weekdays from 7:00 AM to 5:00 PM.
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

subscribeToTableChanges();
loadTableStatus();
updateScheduleNotice();
setInterval(() => {
  if (latestTableData) {
    updateTableStatus(latestTableData);
  }

  updateScheduleNotice();
}, 15 * 1000);