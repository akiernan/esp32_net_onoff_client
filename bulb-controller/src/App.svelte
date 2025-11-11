<script>
  let isOn = false;
  let brightness = 50;
  let colorTemp = 4000;
  let status = '';
  let dstAddress = 0xFFFF; // Broadcast to all nodes by default

  // API endpoint - uses same host as web UI
  const API_ENDPOINT = '/ctl';

  async function sendCommand() {
    // Convert UI values to BLE Mesh CTL format
    const lightness = Math.round((brightness / 100) * 65535);

    const payload = {
      dst: dstAddress,
      lightness: lightness,
      on_off: isOn,
      temperature: colorTemp,
      delta_uv: 0,
      transition_ms: 1000
    };

    try {
      const response = await fetch(API_ENDPOINT, {
        method: 'POST',
        headers: {
          'Content-Type': 'application/json',
        },
        body: JSON.stringify(payload),
      });

      if (response.ok) {
        status = '✓ Command sent successfully';
      } else {
        status = '✗ Failed to send command';
      }
    } catch (error) {
      status = '✗ Connection error';
      console.error('Error:', error);
    }

    setTimeout(() => status = '', 3000);
  }

  function handlePowerToggle() {
    isOn = !isOn;
    sendCommand();
  }

  function handleBrightnessChange() {
    sendCommand();
  }

  function handleColorTempChange() {
    sendCommand();
  }

  function getTempColor(temp) {
    if (temp <= 3000) return '#FFB366';
    if (temp <= 4500) return '#FFD9B3';
    if (temp <= 6000) return '#FFFAED';
    return '#E0F2FF';
  }

  $: bulbColor = isOn ? getTempColor(colorTemp) : '#64748b';
  $: brightnessGradient = isOn
    ? `linear-gradient(to right, #10b981 0%, #10b981 ${brightness}%, #334155 ${brightness}%, #334155 100%)`
    : '#334155';
</script>

<main>
  <div class="container">
    <div class="card">
      <!-- Header -->
      <div class="header">
        <div class="title-section">
          <svg 
            class="bulb-icon" 
            style="color: {bulbColor}; fill: {isOn ? bulbColor : 'none'}"
            viewBox="0 0 24 24" 
            stroke="currentColor" 
            stroke-width="2" 
            stroke-linecap="round"
            stroke-linejoin="round"
          >
            <path d="M15 14c.2-1 .7-1.7 1.5-2.5 1-.9 1.5-2.2 1.5-3.5A6 6 0 0 0 6 8c0 1 .2 2.2 1.5 3.5.7.7 1.3 1.5 1.5 2.5"/>
            <path d="M9 18h6"/>
            <path d="M10 22h4"/>
          </svg>
          <h1>Bulb Control</h1>
        </div>
        {#if status}
          <div class="status">{status}</div>
        {/if}
      </div>

      <!-- Power Switch -->
      <div class="power-section">
        <div class="control-row">
          <div class="label-with-icon">
            <svg class="icon" viewBox="0 0 24 24" stroke="currentColor" stroke-width="2" fill="none">
              <path d="M18.36 6.64a9 9 0 1 1-12.73 0M12 2v10"/>
            </svg>
            <span>Power</span>
          </div>
          <button 
            class="toggle {isOn ? 'on' : 'off'}"
            on:click={handlePowerToggle}
            aria-label="Toggle bulb power {isOn ? 'off' : 'on'}"
          >
            <div class="toggle-slider"></div>
          </button>
        </div>
      </div>

      <!-- Brightness Control -->
      <div class="control-section">
        <div class="control-header">
          <label for="brightness-slider">Brightness</label>
          <span class="value">{brightness}%</span>
        </div>
        <input
          id="brightness-slider"
          type="range"
          min="0"
          max="100"
          bind:value={brightness}
          on:input={handleBrightnessChange}
          disabled={!isOn}
          class="slider"
          style="background: {brightnessGradient}"
        />
      </div>

      <!-- Color Temperature Control -->
      <div class="control-section">
        <div class="control-header">
          <label for="colortemp-slider">Color Temperature</label>
          <span class="value">{colorTemp}K</span>
        </div>
        <input
          id="colortemp-slider"
          type="range"
          min="3000"
          max="5000"
          step="100"
          bind:value={colorTemp}
          on:input={handleColorTempChange}
          disabled={!isOn}
          class="slider temp-slider"
        />
        <div class="temp-labels">
          <span>Warm</span>
          <span>Cool</span>
        </div>
      </div>

      <!-- Mesh Address Configuration -->
      <div class="control-section">
        <div class="control-header">
          <label for="dst-address">Mesh Address</label>
          <span class="value">0x{dstAddress.toString(16).toUpperCase().padStart(4, '0')}</span>
        </div>
        <input
          id="dst-address"
          type="number"
          min="0"
          max="65535"
          bind:value={dstAddress}
          class="address-input"
          placeholder="Destination address (0xFFFF = broadcast)"
        />
        <p class="address-help">
          0xFFFF broadcasts to all nodes. Enter specific node address to target individual lights.
        </p>
      </div>

      <!-- API Info -->
      <div class="api-info">
        <p class="api-label">Endpoint:</p>
        <code class="api-endpoint">{window.location.origin}{API_ENDPOINT}</code>
      </div>
    </div>
  </div>
</main>

<style>
  :global(body) {
    margin: 0;
    padding: 0;
    font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', Roboto, Oxygen, Ubuntu, Cantarell, sans-serif;
  }

  main {
    min-height: 100vh;
    background: linear-gradient(to bottom right, #0f172a, #1e293b, #0f172a);
    display: flex;
    align-items: center;
    justify-content: center;
    padding: 1rem;
  }

  .container {
    width: 100%;
    max-width: 28rem;
  }

  .card {
    background: #1e293b;
    border-radius: 1rem;
    box-shadow: 0 25px 50px -12px rgba(0, 0, 0, 0.5);
    padding: 2rem;
    border: 1px solid #334155;
  }

  .header {
    display: flex;
    align-items: center;
    justify-content: space-between;
    margin-bottom: 2rem;
  }

  .title-section {
    display: flex;
    align-items: center;
    gap: 0.75rem;
  }

  .bulb-icon {
    width: 2rem;
    height: 2rem;
    transition: all 0.3s;
  }

  h1 {
    font-size: 1.5rem;
    font-weight: bold;
    color: white;
    margin: 0;
  }

  .status {
    font-size: 0.75rem;
    color: #34d399;
  }

  .power-section {
    background: rgba(51, 65, 85, 0.5);
    border-radius: 0.75rem;
    padding: 1.5rem;
    margin-bottom: 2rem;
  }

  .control-row {
    display: flex;
    align-items: center;
    justify-content: space-between;
  }

  .label-with-icon {
    display: flex;
    align-items: center;
    gap: 0.75rem;
  }

  .icon {
    width: 1.25rem;
    height: 1.25rem;
    color: #cbd5e1;
  }

  .label-with-icon span {
    color: white;
    font-weight: 500;
  }

  .toggle {
    position: relative;
    width: 4rem;
    height: 2rem;
    border-radius: 9999px;
    border: none;
    cursor: pointer;
    transition: background-color 0.3s;
  }

  .toggle.off {
    background-color: #475569;
  }

  .toggle.on {
    background-color: #10b981;
  }

  .toggle-slider {
    position: absolute;
    top: 0.25rem;
    width: 1.5rem;
    height: 1.5rem;
    background: white;
    border-radius: 9999px;
    box-shadow: 0 2px 4px rgba(0, 0, 0, 0.3);
    transition: transform 0.3s;
  }

  .toggle.off .toggle-slider {
    transform: translateX(0.25rem);
  }

  .toggle.on .toggle-slider {
    transform: translateX(2.25rem);
  }

  .control-section {
    margin-bottom: 2rem;
  }

  .control-header {
    display: flex;
    justify-content: space-between;
    align-items: center;
    margin-bottom: 0.75rem;
  }

  label {
    color: #cbd5e1;
    font-weight: 500;
  }

  .value {
    color: #10b981;
    font-family: 'Courier New', monospace;
    font-size: 0.875rem;
  }

  .slider {
    width: 100%;
    height: 0.5rem;
    border-radius: 0.5rem;
    appearance: none;
    cursor: pointer;
    transition: opacity 0.3s;
  }

  .slider:disabled {
    opacity: 0.5;
    cursor: not-allowed;
  }

  .slider::-webkit-slider-thumb {
    appearance: none;
    width: 1.25rem;
    height: 1.25rem;
    border-radius: 50%;
    background: white;
    cursor: pointer;
    box-shadow: 0 2px 8px rgba(0, 0, 0, 0.3);
  }

  .slider::-moz-range-thumb {
    width: 1.25rem;
    height: 1.25rem;
    border-radius: 50%;
    background: white;
    cursor: pointer;
    border: none;
    box-shadow: 0 2px 8px rgba(0, 0, 0, 0.3);
  }

  .slider:disabled::-webkit-slider-thumb {
    background: #64748b;
  }

  .slider:disabled::-moz-range-thumb {
    background: #64748b;
  }

  .temp-slider {
    background: linear-gradient(to right, #FFB366 0%, #FFD9B3 40%, #FFFAED 70%, #E0F2FF 100%) !important;
  }

  .temp-slider:disabled {
    background: #334155 !important;
  }

  .temp-labels {
    display: flex;
    justify-content: space-between;
    font-size: 0.75rem;
    color: #94a3b8;
    margin-top: 0.5rem;
  }

  .address-input {
    width: 100%;
    background: #0f172a;
    border: 1px solid #334155;
    border-radius: 0.5rem;
    padding: 0.75rem;
    color: white;
    font-size: 0.875rem;
    font-family: 'Courier New', monospace;
    margin-top: 0.5rem;
  }

  .address-input:focus {
    outline: none;
    border-color: #10b981;
  }

  .address-help {
    font-size: 0.75rem;
    color: #64748b;
    margin: 0.5rem 0 0 0;
    line-height: 1.4;
  }

  .api-info {
    margin-top: 2rem;
    padding-top: 1.5rem;
    border-top: 1px solid #334155;
  }

  .api-label {
    font-size: 0.75rem;
    color: #94a3b8;
    margin: 0 0 0.5rem 0;
  }

  .api-endpoint {
    font-size: 0.75rem;
    color: #10b981;
    background: #0f172a;
    padding: 0.5rem 0.75rem;
    border-radius: 0.25rem;
    display: block;
    overflow-x: auto;
  }
</style>
