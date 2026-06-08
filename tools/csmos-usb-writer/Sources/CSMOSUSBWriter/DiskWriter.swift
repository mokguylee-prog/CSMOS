import Foundation

enum DiskWriterError: LocalizedError {
    case authorizationFailed
    case writeFailed(String)
    case cancelled

    var errorDescription: String? {
        switch self {
        case .authorizationFailed: return "Failed to obtain administrator privileges"
        case .writeFailed(let msg): return "Write failed: \(msg)"
        case .cancelled: return "Write cancelled"
        }
    }
}

class DiskWriter: ObservableObject {
    @Published var progress: Double = 0
    @Published var statusText = "Ready"
    @Published var isWriting = false

    func write(imageURL: URL, device: USBDevice, completion: @escaping (Result<Void, Error>) -> Void) {
        guard !isWriting else { return }
        isWriting = true
        progress = 0
        statusText = "Unmounting \(device.bsdName)..."

        unmount(device) { [weak self] result in
            guard let self = self else { return }
            switch result {
            case .success:
                self.statusText = "Writing \(imageURL.lastPathComponent) to \(device.bsdName)..."
                self.executeDD(imageURL: imageURL, device: device, completion: completion)
            case .failure(let error):
                self.isWriting = false
                completion(.failure(error))
            }
        }
    }

    private func unmount(_ device: USBDevice, completion: @escaping (Result<Void, Error>) -> Void) {
        runProcess("/usr/sbin/diskutil", ["unmountDisk", "/dev/\(device.bsdName)"], completion: completion)
    }

    private func executeDD(imageURL: URL, device: USBDevice, completion: @escaping (Result<Void, Error>) -> Void) {
        let imagePath = imageURL.path
        let rawPath = device.rawPath
        let imageSize = fileSize(at: imagePath)
        let totalMB = imageSize > 0 ? Double(imageSize) / (4.0 * 1024.0 * 1024.0) : 100.0

        let script = """
        do shell script "dd if='\(imagePath)' of='\(rawPath)' bs=4m conv=sync 2>&1" with administrator privileges
        """

        DispatchQueue.global(qos: .userInitiated).async { [weak self] in
            guard let self = self else { return }

            var errorDict: NSDictionary?
            let appleScript = NSAppleScript(source: script)
            appleScript?.executeAndReturnError(&errorDict)

            DispatchQueue.main.async {
                guard self.isWriting else { return }
                self.isWriting = false

                if let error = errorDict {
                    let msg = error["NSAppleScriptErrorMessage"] as? String ?? "Unknown error"
                    if msg.contains("-128") {
                        self.statusText = "Write cancelled"
                        completion(.failure(DiskWriterError.cancelled))
                    } else {
                        self.statusText = "Write failed"
                        completion(.failure(DiskWriterError.writeFailed(msg)))
                    }
                } else {
                    self.progress = 1.0
                    self.statusText = "Write complete! Ejecting..."
                    self.eject(device)
                    completion(.success(()))
                }
            }
        }

        DispatchQueue.global(qos: .userInitiated).async { [weak self] in
            while self?.isWriting == true {
                Thread.sleep(forTimeInterval: 0.5)
                DispatchQueue.main.async {
                    guard let self = self, self.progress < 0.95 else { return }
                    self.progress += 1.0 / (totalMB * 2)
                    if self.progress > 0.95 { self.progress = 0.95 }
                }
            }
        }
    }

    private func runProcess(_ path: String, _ args: [String], completion: @escaping (Result<Void, Error>) -> Void) {
        let task = Process()
        task.executableURL = URL(fileURLWithPath: path)
        task.arguments = args
        task.terminationHandler = { process in
            if process.terminationStatus == 0 {
                completion(.success(()))
            } else {
                completion(.failure(DiskWriterError.writeFailed("\(path) returned \(process.terminationStatus)")))
            }
        }
        do { try task.run() } catch { completion(.failure(error)) }
    }

    private func eject(_ device: USBDevice) {
        let task = Process()
        task.executableURL = URL(fileURLWithPath: "/usr/sbin/diskutil")
        task.arguments = ["eject", "/dev/\(device.bsdName)"]
        do { try task.run() } catch {}
    }

    private func fileSize(at path: String) -> UInt64 {
        guard let attrs = try? FileManager.default.attributesOfItem(atPath: path),
              let size = attrs[.size] as? UInt64 else { return 0 }
        return size
    }
}
