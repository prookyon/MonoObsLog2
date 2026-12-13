# SIMBAD Integration Guide

## Overview

The [`SimbadQuery`](include/simbadquery.h:1) class provides an interface to query the SIMBAD astronomical database for celestial object coordinates (Right Ascension and Declination).

## Features

- **Asynchronous queries** - Non-blocking network requests using Qt's signal/slot mechanism
- **VOTable parsing** - Parses SIMBAD's VOTable XML format responses
- **Error handling** - Comprehensive error reporting for network and parsing issues
- **Object name resolution** - Supports common astronomical object naming conventions (e.g., "M31", "NGC 1234", "Betelgeuse")

## Choosing a server

Open **Settings → Misc → SIMBAD server**, choose a server and click **Save Settings**. The next coordinate lookup uses that server.

- Strasbourg (default) — `https://simbad.u-strasbg.fr/simbad/`
- Harvard — `https://simbad.cfa.harvard.edu/simbad/`
- IDIA — `https://simbad.idia.ac.za/simbad/`

## Usage Example

### Basic Usage

```cpp
#include "simbadquery.h"
#include "settingsmanager.h"

// Create query object
SimbadQuery *query = new SimbadQuery(this);

// Connect to signals
connect(query, &SimbadQuery::coordinatesReceived, 
    [](double ra, double dec, const QString &objectName) {
        qDebug() << "Object:" << objectName;
        qDebug() << "RA:" << ra << "degrees";
        qDebug() << "Dec:" << dec << "degrees";
    });

connect(query, &SimbadQuery::errorOccurred,
    [](const QString &error) {
        qDebug() << "Error:" << error;
    });

// Query an object
query->queryObject("M31", m_settingsManager->simbadServer());  // Andromeda Galaxy
```

## API Reference

### Methods

#### `void queryObject(const QString &objectName, const QString &serverUrl)`
Initiates an asynchronous query to SIMBAD for the specified object.

**Parameters:**
- `objectName` - Name of the astronomical object (e.g., "M31", "NGC 1234", "Betelgeuse")
- `serverUrl` - Selected SIMBAD base URL ending in `/simbad/`

**Example:**
```cpp
query->queryObject("M42", m_settingsManager->simbadServer());  // Orion Nebula
```

#### `void cancelQuery()`
Cancels any pending query.

**Example:**
```cpp
query->cancelQuery();
```

### Signals

#### `coordinatesReceived(double ra, double dec, const QString &objectName)`
Emitted when coordinates are successfully retrieved from SIMBAD.

**Parameters:**
- `ra` - Right Ascension in decimal degrees (0-360)
- `dec` - Declination in decimal degrees (-90 to +90)
- `objectName` - The name of the object that was queried

#### `errorOccurred(const QString &error)`
Emitted when an error occurs during the query.

**Parameters:**
- `error` - Error message describing what went wrong

#### `queryStarted(const QString &objectName)`
Emitted when a query begins.

**Parameters:**
- `objectName` - The name of the object being queried

## Coordinate System

SIMBAD returns coordinates in the **ICRS (International Celestial Reference System)** coordinate system:

- **RA (Right Ascension)**: Returned in decimal degrees (0° to 360°)
- **DEC (Declination)**: Returned in decimal degrees (-90° to +90°)

## Supported Object Names

SIMBAD supports various naming conventions:

### Common Catalog Names
- **Messier**: M31, M42, M51
- **NGC**: NGC 1234, NGC 5678
- **IC**: IC 1234
- **Common names**: Andromeda, Betelgeuse, Sirius

### Other Catalogs
- HD, HR, HIP (star catalogs)
- Abell (galaxy clusters)
- UGC, CGCG (galaxy catalogs)
- And many more...

## Error Handling

The class reports errors through the `errorOccurred` signal. Common errors include:

- **Network errors**: No internet connection, timeout, server unreachable
- **Parse errors**: Invalid response format, object not found
- **Invalid input**: Empty object name

## Network Requirements

- **Internet connection required** for querying SIMBAD
- Allow outbound HTTPS connections to the selected server
- **Rate limiting**: SIMBAD may rate-limit excessive queries


## Implementation Details

### VOTable Parsing

The class parses SIMBAD's VOTable XML format response:
1. Locates FIELD elements with UCDs `pos.eq.ra;meta.main` and `pos.eq.dec;meta.main`
2. Extracts corresponding data from TR/TD elements
3. Converts string values to double precision coordinates

### Network Protocol

- **Service**: SIMBAD sim-id service
- The request URL appends `sim-id` to the selected base URL.
- **Method**: GET
- **Format**: VOTable (Virtual Observatory Table format)
- **User Agent**: MonoObsLog/1.0

## Troubleshooting

### No Results for Valid Object

- Check internet connection
- Verify object name spelling
- Try alternative names (e.g., "M31" vs "Andromeda")

### Parse Errors

- SIMBAD may have changed response format
- Network timeout may have truncated response
- Check console output with `qDebug()` enabled

### Network Timeouts

- Default Qt timeout applies
- For slower connections, implement custom timeout handling

## Future Enhancements

Possible improvements:
- Cache results to reduce queries
- Support batch queries
- Return additional object information (type, magnitude, etc.)
- Implement retry logic for failed queries
- Add timeout configuration