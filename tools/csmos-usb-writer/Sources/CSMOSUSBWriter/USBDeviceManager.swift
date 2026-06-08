import Foundation

struct USBDevice: Identifiable, Hashable {
    let id: String
    let bsdName: String
    let name: String
    let size: UInt64
    let isRemovable: Bool

    var sizeString: String {
        ByteCountFormatter.string(fromByteCount: Int64(size), countStyle: .file)
    }

    var rawPath: String {
        "/dev/r" + bsdName
    }
}

class USBDeviceManager: ObservableObject {
    @Published var devices: [USBDevice] = []
    @Published var errorMessage: String?
    @Published var isRefreshing = false

    func refresh() {
        isRefreshing = true
        errorMessage = nil
        DispatchQueue.global(qos: .userInitiated).async { [weak self] in
            self?.enumerateDisks()
        }
    }

    private func enumerateDisks() {
        let result = listExternalDisks()
        DispatchQueue.main.async {
            self.devices = result.sorted { $0.name < $1.name }
            self.isRefreshing = false
        }
    }

    private func listExternalDisks() -> [USBDevice] {
        let task = Process()
        task.executableURL = URL(fileURLWithPath: "/usr/sbin/diskutil")
        task.arguments = ["list", "-plist", "external"]

        let pipe = Pipe()
        task.standardOutput = pipe
        task.standardError = Pipe()

        do {
            try task.run()
            task.waitUntilExit()
        } catch {
            setError("diskutil failed: \(error.localizedDescription)")
            return []
        }

        let data = pipe.fileHandleForReading.readDataToEndOfFile()
        guard let plist = try? PropertyListSerialization.propertyList(from: data, format: nil),
              let dict = plist as? [String: Any],
              let wholeDisks = dict["WholeDisks"] as? [String] else {
            setError("Failed to parse diskutil output")
            return []
        }

        var result: [USBDevice] = []
        for diskID in wholeDisks {
            guard let info = diskInfo(diskID) else { continue }
            let size = info["Size"] as? UInt64 ?? 0
            let name = info["DeviceNode"] as? String ?? diskID
            let mediaName = (info["MediaName"] as? String)?.trimmingCharacters(in: .whitespaces) ?? ""

            let displayName = mediaName.isEmpty ? diskID : "\(mediaName) (\(diskID))"
            let device = USBDevice(
                id: diskID,
                bsdName: name.replacingOccurrences(of: "/dev/", with: ""),
                name: displayName,
                size: size,
                isRemovable: true
            )
            result.append(device)
        }
        return result
    }

    private func diskInfo(_ diskID: String) -> [String: Any]? {
        let task = Process()
        task.executableURL = URL(fileURLWithPath: "/usr/sbin/diskutil")
        task.arguments = ["info", "-plist", diskID]

        let pipe = Pipe()
        task.standardOutput = pipe
        task.standardError = Pipe()

        do {
            try task.run()
            task.waitUntilExit()
        } catch {
            return nil
        }

        let data = pipe.fileHandleForReading.readDataToEndOfFile()
        return try? PropertyListSerialization.propertyList(from: data, format: nil) as? [String: Any]
    }

    private func setError(_ message: String) {
        DispatchQueue.main.async {
            self.errorMessage = message
        }
    }
}
